"""Command lines for running programs on QEMU, one-emu and one-cpu (see docs/spec/platform.md)."""
import dataclasses
import os
import struct
import subprocess

from . import config, toolchain

RAM_BASE = 0x40000000
VIRTIO_SLOTS = {"blk": 0, "net": 1, "gpu": 2, "keyboard": 3, "tablet": 4}
NET_SLOTS = (1, 5, 6)  # first, second and third network interface
HOSTFWD = (("tcp", 8080, 80), ("tcp", 2323, 23), ("tcp", 5555, 5555))
GUI_RES = (1024, 768)


@dataclasses.dataclass
class Result:
    returncode: int
    stdout: str
    stderr: str
    timed_out: bool = False


def run(cmd, timeout, input_text=None, cwd=None, env=None):
    try:
        p = subprocess.run(cmd, input=input_text, capture_output=True, text=True, errors="replace",
                           timeout=timeout, cwd=cwd, env=env,
                           stdin=None if input_text is not None else subprocess.DEVNULL)
        return Result(p.returncode, p.stdout, p.stderr)
    except subprocess.TimeoutExpired as e:
        def s(x):
            return x.decode("utf-8", "replace") if isinstance(x, bytes) else (x or "")
        return Result(-1, s(e.stdout), s(e.stderr), timed_out=True)


def elf_load_info(path):
    """(lowest PT_LOAD physical address, entry point) of an ELF64 little-endian file."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"\x7fELF" or data[4] != 2:
        raise ValueError(f"{path}: not an ELF64 file")
    entry, phoff = struct.unpack_from("<QQ", data, 24)
    phentsize, phnum = struct.unpack_from("<HH", data, 54)
    loads = []
    for i in range(phnum):
        p_type, _, _, _, p_paddr = struct.unpack_from("<IIQQQ", data, phoff + i * phentsize)
        if p_type == 1:
            loads.append(p_paddr)
    return min(loads), entry


class Platform:
    def __init__(self, knobs, tools=None):
        self.knobs = knobs
        self.tools = tools or config.Tools()

    # ---- bare metal (semihosting) ----------------------------------------
    def baremetal_cmd(self, elf, platform=None, extra=()):
        platform = platform or self.knobs["PLATFORM"]
        if platform == "qemu":
            return [self.tools.qemu_system, "-M", "virt,gic-version=2", "-cpu", "max", "-m", "128M",
                    "-display", "none", "-monitor", "none", "-chardev", "stdio,id=con,mux=on",
                    "-serial", "chardev:con", "-semihosting-config", "enable=on,target=native,chardev=con",
                    "-global", "virtio-mmio.force-legacy=false", "-kernel", elf] + list(extra)
        if platform == "emu":
            self._require(self.tools.one_emu, "one-emu")
            return [self.tools.one_emu, "--system", elf, "--semihosting", "--mem", "128M",
                    "--sve-vl", self.knobs["SVE_VL"]] + list(extra)
        if platform == "rtl":
            self._require(self.tools.one_cpu, "one-cpu-sim", probe=["--probe"])
            base, entry = elf_load_info(elf)
            binfile = elf + ".bin"
            if not os.path.exists(binfile) or os.path.getmtime(binfile) < os.path.getmtime(elf):
                toolchain.run_tool([self.tools.llvm_objcopy, "-O", "binary", elf, binfile])
            return [self.tools.one_cpu, binfile, "--base", hex(base), "--entry", hex(entry)] + list(extra)
        raise config.ConfigError(f"unknown platform {platform}")

    # ---- Linux user mode ---------------------------------------------------
    def user_cmd(self, exe, args=(), runner=None):
        runner = runner or self.knobs["USER_RUN"]
        if runner == "qemu":
            return [self.tools.qemu_user, "-cpu", "max", exe] + list(args)
        self._require(self.tools.one_emu, "one-emu")
        return [self.tools.one_emu, "--user", exe] + list(args)

    # ---- OneOS -------------------------------------------------------------
    def os_cmd(self, platform=None, gui=None, net=None, qmp=None, interactive=False,
               netsim_ports=None, mac=None, disk=None, mem="512M"):
        platform = platform or self.knobs["PLATFORM"]
        gui = gui or self.knobs["GUI"]
        net = net or self.knobs["NET"]
        disk = disk or self.tools.fs_img
        if not os.path.exists(self.tools.kernel):
            raise toolchain.Unimplemented("OneOS kernel (build/os/kernel.elf)")
        if platform == "qemu":
            cmd = [self.tools.qemu_system, "-M", "virt,gic-version=2", "-cpu", "max", "-m", mem,
                   "-kernel", self.tools.kernel, "-global", "virtio-mmio.force-legacy=false",
                   "-serial", "mon:stdio" if interactive else "stdio", "-monitor", "none"]
            if os.path.exists(disk):
                cmd += ["-drive", f"file={disk},if=none,format=raw,id=hd0",
                        "-device", f"virtio-blk-device,drive=hd0,bus=virtio-mmio-bus.{VIRTIO_SLOTS['blk']}"]
            if net == "user":
                fwd = ",".join(f"hostfwd={p}::{h}-:{g}" for p, h, g in HOSTFWD)
                cmd += ["-netdev", f"user,id=n0,{fwd}",
                        "-device", f"virtio-net-device,netdev=n0,bus=virtio-mmio-bus.{NET_SLOTS[0]}"]
            elif net == "netsim":
                for i, (sw, local) in enumerate(netsim_ports):
                    cmd += ["-netdev", f"socket,id=n{i},udp=127.0.0.1:{sw},localaddr=127.0.0.1:{local}",
                            "-device", f"virtio-net-device,netdev=n{i},bus=virtio-mmio-bus.{NET_SLOTS[i]}"
                            + (f",mac={mac[i]}" if mac else "")]
            if gui != "off":
                w, h = GUI_RES
                cmd += ["-device", f"virtio-gpu-device,xres={w},yres={h},bus=virtio-mmio-bus.{VIRTIO_SLOTS['gpu']}",
                        "-device", f"virtio-keyboard-device,bus=virtio-mmio-bus.{VIRTIO_SLOTS['keyboard']}",
                        "-device", f"virtio-tablet-device,bus=virtio-mmio-bus.{VIRTIO_SLOTS['tablet']}"]
            cmd += ["-display", "gtk" if gui == "on" else "none"]
            if qmp:
                cmd += ["-qmp", f"unix:{qmp},server=on,wait=off"]
            return cmd
        if platform == "emu":
            self._require(self.tools.one_emu, "one-emu")
            cmd = [self.tools.one_emu, "--system", self.tools.kernel, "--mem", mem, "--sve-vl", self.knobs["SVE_VL"]]
            if os.path.exists(disk):
                cmd += ["--disk", disk]
            if net == "user":
                cmd += ["--net", "user," + ",".join(f"hostfwd={p}::{h}-:{g}" for p, h, g in HOSTFWD)]
            elif net == "netsim":
                for i, (sw, local) in enumerate(netsim_ports):
                    cmd += ["--net", f"socket,udp=127.0.0.1:{sw},local=127.0.0.1:{local},if={i}"
                            + (f",mac={mac[i]}" if mac else "")]
            if gui != "off":
                cmd += ["--gui" if gui == "on" else "--headless"]
            if qmp:
                cmd += ["--qmp", f"unix:{qmp}"]
            return cmd
        if platform == "rtl":
            cmd = self.baremetal_cmd(self.tools.kernel, "rtl")
            if os.path.exists(disk):
                cmd += ["--disk", disk]
            return cmd
        raise config.ConfigError(f"unknown platform {platform}")

    def _require(self, path, name, probe=("--version",)):
        if not config.probe_implemented([path] + list(probe)):
            raise toolchain.Unimplemented(name)
