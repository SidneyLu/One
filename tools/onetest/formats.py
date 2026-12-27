"""Test formats. Each format turns one test (a file or directory under tests/) into a Result."""
import glob
import os
import re
import shlex
import shutil
import subprocess
import sys
import threading
import time

from . import config, platform, toolchain

PASS, FAIL, TODO, SKIP = "PASS", "FAIL", "TODO", "SKIP"
ONETEST = [sys.executable, os.path.join(config.ROOT, "tools", "onetest")]


class Result:
    def __init__(self, status, message="", output="", duration=0.0):
        self.status, self.message, self.output, self.duration = status, message, output, duration


class Context:
    """Everything a format needs: knobs, tools, toolchain, platform, run mode."""

    def __init__(self, knobs, ref_mode=False, record=False):
        self.knobs = knobs
        self.tools = config.Tools()
        self.tc = toolchain.Toolchain(knobs, self.tools)
        self.platform = platform.Platform(knobs, self.tools)
        self.ref_mode = ref_mode
        self.record = record
        self._lock = threading.Lock()
        self._rt_cache = {}

    def env(self):
        e = dict(os.environ)
        e.update(self.knobs.as_dict())
        e["PATH"] = self.tools.llvm_bin + os.pathsep + e.get("PATH", "")
        if self.ref_mode:
            e["ONE_REF_MODE"] = "1"
        return e

    def build_dir(self, kind, *parts):
        d = os.path.join(config.BUILD, "tests", kind, *parts)
        os.makedirs(d, exist_ok=True)
        return d

    # The C test runtime is infrastructure: always built with the reference toolchain.
    def rt_objects(self, rt_rel, features, target):
        key = (rt_rel, features, target)
        with self._lock:
            if key in self._rt_cache:
                return self._rt_cache[key]
            ref = toolchain.Toolchain(config.Knobs.from_env(env={}, ref=True), self.tools)
            src_dir = os.path.join(config.TESTS, rt_rel)
            out = self.build_dir("rt", rt_rel.replace("/", "_"), f"{target}-{features}")
            objs = []
            for src in sorted(glob.glob(os.path.join(src_dir, "*.[csS]"))):
                obj = os.path.join(out, os.path.basename(src) + ".o")
                if not _fresh(obj, [src] + glob.glob(os.path.join(src_dir, "*.h"))):
                    ref.compile(src, obj, target, features, "2", "obj", ["-I", src_dir])
                objs.append(obj)
            self._rt_cache[key] = objs
            return objs


def _fresh(out, deps):
    if not os.path.exists(out):
        return False
    t = os.path.getmtime(out)
    return all(os.path.getmtime(d) <= t for d in deps if os.path.exists(d))


def directives(path, name):
    """Values of `ONETEST-<name>:` comments in a source file."""
    vals = []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.search(rf"ONETEST-{name}:\s*(.*)$", line)
            if m:
                vals += shlex.split(m.group(1))
    return vals


def _knob_tag(ctx, names):
    return ctx.knobs.tag(names)


def _compare(expected_path, actual, record):
    if record or not os.path.exists(expected_path):
        if record:
            with open(expected_path, "w", encoding="utf-8", newline="\n") as f:
                f.write(actual)
            return Result(PASS, "golden written")
        return Result(FAIL, f"missing golden {os.path.relpath(expected_path, config.ROOT)} (run make golden)")
    with open(expected_path, encoding="utf-8", errors="replace") as f:
        expected = f.read()
    if expected == actual:
        return Result(PASS)
    exp_lines, act_lines = expected.splitlines(), actual.splitlines()
    for i in range(max(len(exp_lines), len(act_lines))):
        e = exp_lines[i] if i < len(exp_lines) else "<EOF>"
        a = act_lines[i] if i < len(act_lines) else "<EOF>"
        if e != a:
            return Result(FAIL, f"output differs at line {i + 1}: expected {e!r}, got {a!r}", actual)
    return Result(FAIL, "output differs", actual)


# --------------------------------------------------------------------------- lit
LIT_TOOLS = {
    # placeholder: (kind, stage or attribute)
    "%cc": ("stage", "fe"), "%opt": ("stage", "opt"), "%llc": ("stage", "llc"), "%lli": ("stage", "lli"),
    "%mc": ("stage", "mc"), "%ld": ("stage", "ld"), "%ar": ("stage", "ar"),
    "%objdump": ("stage", "objdump"), "%readelf": ("stage", "readelf"),
    "%tblgen": ("one", "one-tblgen"), "%emu": ("path", "one_emu"),
    "%clang": ("ref", "clang"), "%ref_mc": ("ref", "llvm_mc"), "%ref_ld": ("ref", "ld_lld"),
    "%ref_objdump": ("ref", "llvm_objdump"), "%ref_readelf": ("ref", "llvm_readelf"),
    "%ref_tblgen": ("ref", "llvm_tblgen"), "%objcopy": ("ref", "llvm_objcopy"),
}


def _lit_tool(ctx, name):
    kind, what = LIT_TOOLS[name]
    if kind == "stage":
        return " ".join(shlex.quote(c) for c in ctx.tc.cmd(what))
    if name == "%emu" and ctx.ref_mode:  # QEMU plays one-emu so that the tests themselves get validated
        return " ".join(map(shlex.quote, ONETEST + ["emu-shim"]))
    if name == "%tblgen" and ctx.ref_mode:
        return shlex.quote(ctx.tools.llvm_tblgen)
    if kind in ("one", "path"):
        path = ctx.tools.one(what) if kind == "one" else getattr(ctx.tools, what)
        if not config.probe_implemented([path, "--version"]):
            raise toolchain.Unimplemented(os.path.basename(path))
        return shlex.quote(path)
    return shlex.quote(getattr(ctx.tools, what))


def run_lit(ctx, test):
    path = test.path
    runs, requires, cur = [], [], ""
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.search(r"\bRUN:\s?(.*)$", line)
            if m:
                part = m.group(1).rstrip()
                if part.endswith("\\"):
                    cur += part[:-1] + " "
                    continue
                runs.append(cur + part)
                cur = ""
                continue
            m = re.search(r"\bREQUIRES:\s*(.*)$", line)
            if m:
                requires += [r.strip() for r in m.group(1).split(",") if r.strip()]
    if not runs:
        return Result(FAIL, "no RUN lines")
    for r in requires:
        if not _capability(ctx, r):
            return Result(SKIP, f"requires {r}")
    tmp = os.path.join(config.BUILD, "tests", "lit", test.id + ".tmp")
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp, exist_ok=True)
    src_dir = os.path.dirname(path)
    fixed = {
        "%s": shlex.quote(path), "%S": shlex.quote(src_dir), "%p": shlex.quote(src_dir),
        "%t": shlex.quote(os.path.join(tmp, "t")), "%T": shlex.quote(tmp),
        "%xcc": " ".join(map(shlex.quote, ONETEST + ["xcc"])),
        "%run_user": " ".join(map(shlex.quote, ONETEST + ["runuser"])),
        "%run_bare": " ".join(map(shlex.quote, ONETEST + ["runbare"])),
        "%rt": shlex.quote(os.path.join(config.TESTS, "cc", "rt")),
        "%tests": shlex.quote(config.TESTS),
        "%root": shlex.quote(config.ROOT),
        "%qemu_trace": " ".join(map(shlex.quote, [sys.executable, os.path.join(config.ROOT, "tools", "qemu-trace")])),
    }
    keys = sorted(list(fixed) + list(LIT_TOOLS), key=len, reverse=True)
    pattern = re.compile("|".join(re.escape(k) for k in keys) + r"(?![A-Za-z_])")
    output = []
    for run in runs:
        cmd = pattern.sub(lambda m: fixed[m.group(0)] if m.group(0) in fixed else _lit_tool(ctx, m.group(0)), run)
        p = subprocess.run(["bash", "-o", "pipefail", "-c", cmd], cwd=tmp, env=ctx.env(), capture_output=True,
                           text=True, errors="replace", timeout=test.cfg.get("timeout", 120))
        output.append(f"$ {cmd}\n{p.stdout}{p.stderr}")
        if "ONE_UNIMPLEMENTED" in p.stdout + p.stderr:
            return Result(TODO, "uses an unimplemented tool", "\n".join(output))
        if p.returncode != 0:
            return Result(FAIL, f"RUN line failed (exit {p.returncode})", "\n".join(output))
    return Result(PASS, output="\n".join(output))


def _capability(ctx, name):
    if name == "internet":
        return os.environ.get("ONE_INTERNET") == "1"
    if name == "verilator":
        return bool(ctx.tools.verilator)
    if name == "llvm-tblgen":
        return bool(ctx.tools.llvm_tblgen)
    return True


# ------------------------------------------------------------------------ golden
def _sources(test):
    if os.path.isdir(test.path):
        return sorted(glob.glob(os.path.join(test.path, "*.c")) + glob.glob(os.path.join(test.path, "*.s")))
    return [test.path]


def build_program(ctx, test, target, kind="golden"):
    cfg = test.cfg
    features = cfg.get("features", "int")
    srcs = _sources(test)
    first = srcs[0]
    cflags = [c.replace("%S", os.path.dirname(first)) for c in list(cfg.get("cflags", [])) + directives(first, "CFLAGS")]
    rt = cfg.get("rt")
    if rt:
        cflags += ["-I", os.path.join(config.TESTS, rt)]
    tag = _knob_tag(ctx, ["FE_IMPL", "OPT_IMPL", "LLC_IMPL", "MC_IMPL", "LD_IMPL", "LIBC_IMPL"])
    out_dir = ctx.build_dir(kind, tag, target, os.path.dirname(test.id))
    exe = os.path.join(out_dir, os.path.basename(test.id) + ".exe")
    deps = srcs + glob.glob(os.path.join(os.path.dirname(first), "*.h"))
    if not _fresh(exe, deps):
        objs = []
        for i, src in enumerate(srcs):
            obj = os.path.join(out_dir, f"{os.path.basename(test.id)}.{i}.o")
            ctx.tc.compile(src, obj, target, features, cfg.get("opt", "2"), "obj", cflags)
            objs.append(obj)
        if rt:
            objs += ctx.rt_objects(rt, features, target)
        ctx.tc.link(objs, exe, target)
    return exe


def run_golden(ctx, test):
    target = test.cfg.get("target", "linux-nolibc")
    exe = build_program(ctx, test, target)
    args = directives(_sources(test)[0], "ARGS")
    workdir = ctx.build_dir("run", test.id)
    shutil.rmtree(workdir, ignore_errors=True)
    os.makedirs(workdir)
    res = platform.run(ctx.platform.user_cmd(exe, args), test.cfg.get("timeout", 60), cwd=workdir)
    if res.timed_out:
        return Result(FAIL, "timeout", res.stdout + res.stderr)
    if "ONE_UNIMPLEMENTED" in res.stderr:
        return Result(TODO, "runner not implemented")
    actual = res.stdout + f"[exit {res.returncode}]\n"
    return _compare(test.expected_path, actual, ctx.record)


# --------------------------------------------------------------------------- isa
def run_isa(ctx, test):
    cfg = test.cfg
    features = cfg.get("features", "int")
    tag = _knob_tag(ctx, ["FE_IMPL", "MC_IMPL", "LD_IMPL"])
    out_dir = ctx.build_dir("isa", tag, os.path.dirname(test.id))
    elf = os.path.join(out_dir, os.path.basename(test.id) + ".elf")
    crt = os.path.join(config.TESTS, cfg["crt"])
    script = os.path.join(config.TESTS, cfg["ldscript"])
    common = glob.glob(os.path.join(os.path.dirname(crt), "*"))
    libs = [os.path.join(config.TESTS, l) for l in cfg.get("lib", [])]
    if not _fresh(elf, [test.path] + common + libs):
        crt_obj = os.path.join(out_dir, os.path.basename(test.id) + ".crt.o")
        obj = os.path.join(out_dir, os.path.basename(test.id) + ".o")
        ctx.tc.compile(crt, crt_obj, "baremetal", features)
        ctx.tc.compile(test.path, obj, "baremetal", features, "2", "obj",
                       ["-I", os.path.dirname(crt)] + list(cfg.get("cflags", [])))
        lib_objs = []
        for i, lib in enumerate(libs):
            lib_objs.append(os.path.join(out_dir, f"{os.path.basename(test.id)}.lib{i}.o"))
            ctx.tc.compile(lib, lib_objs[-1], "baremetal", features)
        ctx.tc.link([crt_obj, obj] + lib_objs, elf, "baremetal", script=script)
    timeout = cfg.get("timeout", 30) * (20 if ctx.knobs["PLATFORM"] == "rtl" else 1)
    res = platform.run(ctx.platform.baremetal_cmd(elf), timeout)
    out = res.stdout + res.stderr
    if res.timed_out:
        return Result(FAIL, "timeout", out)
    if res.returncode == 99 and "ONE_UNIMPLEMENTED" in out:
        return Result(TODO, "platform not implemented")
    lines = [l for l in res.stdout.splitlines() if l.strip()]
    if res.returncode == 0 and lines and lines[-1].strip() == "PASS":
        # `ONETEST-OUTPUT: text` lines must appear in this order (UART output, messages, ...)
        pos = 0
        for want in _output_directives(test.path):
            while pos < len(lines) and lines[pos].strip() != want:
                pos += 1
            if pos == len(lines):
                return Result(FAIL, f"expected output line missing: {want!r}", out)
            pos += 1
        return Result(PASS)
    last = lines[-1] if lines else "(no output)"
    return Result(FAIL, f"exit {res.returncode}: {last}", out)


def _output_directives(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return [m.group(1).strip() for m in (re.search(r"ONETEST-OUTPUT:\s?(.*)$", l) for l in f) if m]


# ------------------------------------------------------------------- os / net programs
def run_program_on_linux(ctx, test):
    """Reference validation of OS/network test programs: glibc build on qemu-aarch64."""
    exe = build_program(ctx, test, "linux", kind="linuxref")
    args = directives(_sources(test)[0], "ARGS")
    workdir = ctx.build_dir("linuxref-run", test.id)
    shutil.rmtree(workdir, ignore_errors=True)
    os.makedirs(workdir)
    res = platform.run(ctx.platform.user_cmd(exe, args, runner="qemu"), test.cfg.get("timeout", 60), cwd=workdir)
    if res.timed_out:
        return Result(FAIL, "timeout", res.stdout + res.stderr)
    return _compare(test.expected_path, res.stdout + f"[exit {res.returncode}]\n", ctx.record)


def run_os_program(ctx, test):
    if ctx.ref_mode:
        return run_program_on_linux(ctx, test)
    from . import oneos
    return oneos.run_program(ctx, test)


def run_scenario(ctx, test):
    if ctx.ref_mode:
        return Result(TODO, "needs OneOS (no reference implementation)")
    from . import oneos
    return oneos.run_scenario(ctx, test)


# ------------------------------------------------------------------------ script
def run_script(ctx, test):
    t0 = time.time()
    p = subprocess.run([sys.executable, test.path], cwd=os.path.dirname(test.path), env=ctx.env(),
                       capture_output=True, text=True, errors="replace", timeout=test.cfg.get("timeout", 120))
    out = p.stdout + p.stderr
    if "ONE_UNIMPLEMENTED" in out:
        return Result(TODO, "uses an unimplemented component", out, time.time() - t0)
    return Result(PASS if p.returncode == 0 else FAIL, f"exit {p.returncode}" if p.returncode else "", out)


FORMATS = {
    "lit": run_lit,
    "golden": run_golden,
    "isa": run_isa,
    "os": run_os_program,
    "net": lambda ctx, t: run_scenario(ctx, t) if t.path.endswith(".json") else run_os_program(ctx, t),
    "gui": run_scenario,
    "consistency": run_scenario,
    "osboot": run_scenario,
    "script": run_script,
}

DEFAULT_SUFFIXES = {
    "lit": [".s", ".ll", ".c", ".test", ".td"],
    "golden": [".c"],
    "isa": [".s", ".S", ".c"],
    "os": [".c"],
    "net": [".c", ".json"],
    "gui": [".json"],
    "consistency": [".json"],
    "osboot": [".json"],
    "script": [".py"],
}
