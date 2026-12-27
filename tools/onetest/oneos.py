"""Running tests inside OneOS: test images, serial shell sessions and scenarios.

Contract with OneOS (docs/labs/os/os-08.md): the shell prints the prompt "$ " and
supports `;`, `cd` and `$?`; the test image contains /etc/onetest.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

from . import config, formats, toolchain
from .formats import FAIL, PASS, Result

ROOTFS = os.path.join(config.BUILD, "os", "rootfs")
TOOLS_DIR = os.path.join(config.ROOT, "tools")
BOOT_TIMEOUT = {"qemu": 60, "emu": 300, "rtl": 3600}


def require_oneos(ctx, gui=False):
    if not os.path.exists(ctx.tools.kernel):
        raise toolchain.Unimplemented("OneOS kernel (build/os/kernel.elf)")
    if not config.probe_implemented([ctx.tools.mkfs, "--version"]):
        raise toolchain.Unimplemented("mkfs")
    if not os.path.exists(os.path.join(ROOTFS, "bin", "sh")):
        raise toolchain.Unimplemented("OneOS shell (/bin/sh)")
    if gui and not os.path.exists(os.path.join(ROOTFS, "bin", "wm")):
        raise toolchain.Unimplemented("OneOS window server (/bin/wm)")


def build_image(ctx, files, extra_etc=None):
    """Copy build/os/rootfs, add {dest: src} files and test-mode markers, run mkfs."""
    base = os.path.join(config.BUILD, "tests", "oneos")
    os.makedirs(base, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix="img-", dir=base)
    root = os.path.join(tmp, "rootfs")
    shutil.copytree(ROOTFS, root, symlinks=True)
    for dest, src in files.items():
        d = os.path.join(root, dest)
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copy2(src, d)
    os.makedirs(os.path.join(root, "etc"), exist_ok=True)
    with open(os.path.join(root, "etc", "onetest"), "w") as f:
        f.write("1\n")
    for name, text in (extra_etc or {}).items():
        with open(os.path.join(root, "etc", name), "w", newline="\n") as f:
            f.write(text)
    img = os.path.join(tmp, "fs.img")
    toolchain.run_tool([ctx.tools.mkfs, "-o", img, "--size", "64M", root])
    return img, tmp


class Session:
    """A running VM whose serial console is attached to our pipes."""

    def __init__(self, cmd, log_path=None):
        self.cmd = cmd
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.buf = ""
        self.cond = threading.Condition()
        self.log = open(log_path, "w", encoding="utf-8") if log_path else None
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        fd = self.p.stdout.fileno()
        while True:
            chunk = os.read(fd, 4096)
            if not chunk:
                break
            text = chunk.decode("utf-8", "replace").replace("\r", "")
            with self.cond:
                self.buf += text
                if self.log:
                    self.log.write(text)
                    self.log.flush()
                self.cond.notify_all()

    def wait(self, pattern, timeout, start=0):
        rx = re.compile(pattern, re.M)
        deadline = time.time() + timeout
        with self.cond:
            while True:
                m = rx.search(self.buf, start)
                if m:
                    return m
                left = deadline - time.time()
                if left <= 0 or self.p.poll() is not None:
                    tail = self.buf[-2000:]
                    raise TimeoutError(f"waiting for /{pattern}/ ({'VM exited' if self.p.poll() is not None else 'timeout'})\n{tail}")
                self.cond.wait(min(left, 0.5))

    def wait_prompt(self, timeout, start=0):
        return self.wait(r"\$ \Z", timeout, start)

    def send(self, text):
        self.p.stdin.write(text.encode())
        self.p.stdin.flush()

    def run(self, cmdline, timeout=60):
        mark = len(self.buf)
        self.send(cmdline + '; echo "@@rc=$?"\n')
        m = self.wait(r"@@rc=(\d+)$", timeout, mark)
        lines = self.buf[mark:m.start()].split("\n")
        if lines and cmdline.split(";")[0].strip() in lines[0]:
            lines = lines[1:]
        self.wait_prompt(timeout, m.end())
        return "\n".join(lines), int(m.group(1))

    def close(self):
        if self.p.poll() is None:
            try:
                self.send("poweroff\n")
                self.p.wait(timeout=5)
            except (OSError, subprocess.TimeoutExpired):
                self.p.kill()
        if self.log:
            self.log.close()


def _boot(ctx, img, test, **kw):
    log = os.path.join(config.BUILD, "tests", "oneos", test.id.replace("/", "_") + ".log")
    s = Session(ctx.platform.os_cmd(disk=img, **kw), log_path=log)
    s.wait_prompt(BOOT_TIMEOUT[kw.get("platform") or ctx.knobs["PLATFORM"]])
    return s


def run_program(ctx, test):
    require_oneos(ctx)
    exe = formats.build_program(ctx, test, "oneos", kind="oneos")
    name = os.path.basename(test.id).rsplit(".", 1)[0]
    img, tmp = build_image(ctx, {f"test/{name}": exe})
    s = None
    try:
        s = _boot(ctx, img, test, net="user" if test.cfg["format"] == "net" else "off", gui="off")
        args = " ".join(formats.directives(test.path, "ARGS"))
        out, rc = s.run(f"cd /test; ./{name} {args}".rstrip(), test.cfg.get("timeout", 60) * 5)
    except TimeoutError as e:
        return Result(FAIL, "timeout inside OneOS", str(e))
    finally:
        if s:
            s.close()
        shutil.rmtree(tmp, ignore_errors=True)
    return formats._compare(test.expected_path, out + f"[exit {rc}]\n", ctx.record)


# ------------------------------------------------------------------ scenarios
def _tool_module(name):
    path = os.path.join(TOOLS_DIR, name)
    if path not in sys.path:
        sys.path.insert(0, path)
    return __import__(name)


def run_scenario(ctx, test):
    with open(test.path, encoding="utf-8") as f:
        spec = json.load(f)
    kind = test.cfg["format"]
    try:
        if kind == "osboot":
            return _run_osboot(ctx, test, spec)
        if kind == "gui":
            return _run_gui(ctx, test, spec)
        if kind == "net":
            return _run_net(ctx, test, spec)
        return _run_consistency(ctx, test, spec)
    except TimeoutError as e:
        return Result(FAIL, "timeout", str(e))


def _run_osboot(ctx, test, spec):
    """Kernel-only scenario: boot and match the boot log (docs/spec/oneos-contract.md §1)."""
    if not os.path.exists(ctx.tools.kernel):
        raise toolchain.Unimplemented("OneOS kernel (build/os/kernel.elf)")
    disk = ctx.tools.fs_img if spec.get("disk") and os.path.exists(ctx.tools.fs_img) else "/nonexistent"
    log = os.path.join(config.BUILD, "tests", "oneos", test.id.replace("/", "_") + ".log")
    os.makedirs(os.path.dirname(log), exist_ok=True)
    s = Session(ctx.platform.os_cmd(disk=disk, net=spec.get("net", "off"), gui=spec.get("gui", "off")), log_path=log)
    scale = {"qemu": 1, "emu": 5, "rtl": 60}[ctx.knobs["PLATFORM"]]
    cursor = 0
    try:
        for step in spec["steps"]:
            if "wait" in step:
                cursor = s.wait(step["wait"], step.get("timeout", 30) * scale, cursor).end()
            elif "send" in step:
                s.send(step["send"])
        return Result(PASS)
    finally:
        s.close()


def _run_gui(ctx, test, spec):
    require_oneos(ctx, gui=spec.get("needs_wm", True))
    guitest = _tool_module("guitest")
    img, tmp = build_image(ctx, {})
    qmp_path = os.path.join(tmp, "qmp.sock")
    s = None
    try:
        s = _boot(ctx, img, test, gui="headless", qmp=qmp_path, net="user")
        if "http" in spec:
            page = spec["http"]
            netsim = _tool_module("netsim")
            ok, msg = netsim.HostActions().do({"host": "serve_http", "port": page["port"],
                                               "dir": _from_test(test, page["dir"])})
            if not ok:
                return Result(FAIL, msg)
        qmp = guitest.QMP(qmp_path)
        baseline = os.path.join(os.path.dirname(test.path), "baseline")
        shots = os.path.join(config.BUILD, "tests", "gui", "shots")
        ok, msg = guitest.run_steps(spec, s, qmp, baseline, shots, record=ctx.record)
        qmp.close()
        return Result(PASS if ok else FAIL, msg)
    finally:
        if s:
            s.close()
        shutil.rmtree(tmp, ignore_errors=True)


def _from_test(test, path):
    return path if os.path.isabs(path) else os.path.normpath(os.path.join(os.path.dirname(test.path), path))


def _run_net(ctx, test, spec):
    require_oneos(ctx)
    netsim = _tool_module("netsim")
    sessions, switch, tmps = {}, None, []
    files = {dest.lstrip("/"): _from_test(test, rel) for dest, rel in spec.get("files", {}).items()}
    try:
        if "topology" in spec:
            topo_path = _from_test(test, spec["topology"])
            switch, plan = netsim.start_topology(topo_path, os.path.join(config.BUILD, "tests", "netsim"))
            for node, info in plan.items():
                if info.get("type") == "tap":
                    continue
                img, tmp = build_image(ctx, files, {"net.conf": info["net_conf"]})
                tmps.append(tmp)
                sessions[node] = _boot(ctx, img, test, platform=info.get("platform"), net="netsim",
                                       netsim_ports=info["ports"], mac=info["macs"])
        else:
            img, tmp = build_image(ctx, files, {"net.conf": spec.get("net_conf", "dhcp\n")})
            tmps.append(tmp)
            sessions["oneos"] = _boot(ctx, img, test, net="user")
        host = netsim.HostActions()
        for i, step in enumerate(spec["steps"], 1):
            if step.get("host") == "serve_http" and "dir" in step and not os.path.isabs(step["dir"]):
                step = dict(step, dir=_from_test(test, step["dir"]))
            ok, msg = _net_step(step, sessions, host)
            if not ok:
                return Result(FAIL, f"step {i}: {msg}")
        return Result(PASS)
    finally:
        for s in sessions.values():
            s.close()
        if switch:
            switch.stop()
        for t in tmps:
            shutil.rmtree(t, ignore_errors=True)


def _net_step(step, sessions, host):
    if "cmd" in step:
        node = step.get("node", "oneos")
        out, rc = sessions[node].run(step["cmd"], step.get("timeout", 60))
        if "rc" in step and rc != step["rc"]:
            return False, f"{node}: `{step['cmd']}` exited {rc}\n{out}"
        if "expect" in step and not re.search(step["expect"], out, re.M):
            return False, f"{node}: `{step['cmd']}` output does not match /{step['expect']}/\n{out}"
        return True, ""
    if "host" in step:
        return host.do(step)
    if "sleep" in step:
        time.sleep(step["sleep"] / 1000)
        return True, ""
    return False, f"unknown step {step}"


def _run_consistency(ctx, test, spec):
    """Run the same commands on QEMU and one-emu; serial output must match."""
    require_oneos(ctx)
    outputs = {}
    for plat in ("qemu", "emu"):
        img, tmp = build_image(ctx, {})
        s = None
        try:
            s = _boot(ctx, img, test, platform=plat, net="off", gui="off")
            outputs[plat] = [s.run(c, spec.get("timeout", 120)) for c in spec["commands"]]
        finally:
            if s:
                s.close()
            shutil.rmtree(tmp, ignore_errors=True)
    for cmd, a, b in zip(spec["commands"], outputs["qemu"], outputs["emu"]):
        if a != b:
            return Result(FAIL, f"`{cmd}` differs between QEMU and one-emu", f"--- qemu\n{a}\n--- emu\n{b}")
    return Result(PASS)
