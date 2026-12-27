"""one-emu --gdb: gdb-multiarch connects, single-steps and reads registers (emu-05).
In reference mode QEMU's gdbstub plays the part of one-emu."""
import re
import socket
import subprocess
import sys
import time

from common import REF_MODE, TOOLS, build_program, emu_implemented, unimplemented


def free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


if not REF_MODE and not emu_implemented():
    unimplemented("one-emu")
tmp, elf, _ = build_program()
port = free_port()
if REF_MODE:
    cmd = [TOOLS.qemu_system, "-M", "virt,gic-version=2", "-cpu", "max", "-m", "128M", "-display", "none",
           "-monitor", "none", "-serial", "none", "-semihosting-config", "enable=on,target=native",
           "-kernel", elf, "-S", "-gdb", f"tcp:127.0.0.1:{port}"]
else:
    cmd = [TOOLS.one_emu, "--system", elf, "--semihosting", "--gdb", f"tcp:{port}"]
emu = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    for _ in range(50):
        try:
            socket.create_connection(("127.0.0.1", port), timeout=1).close()
            break
        except OSError:
            time.sleep(0.2)
    gdb = subprocess.run(["gdb-multiarch", "-batch", "-nx", "-ex", "set architecture aarch64",
                          "-ex", f"target remote 127.0.0.1:{port}", "-ex", "stepi 3",
                          "-ex", "info registers x0 x1 x2 pc", "-ex", "kill"],
                         capture_output=True, text=True, timeout=120)
finally:
    emu.kill()
out = gdb.stdout + gdb.stderr
print(out)
regs = dict(re.findall(r"^(x0|x1|x2|pc)\s+(0x[0-9a-f]+)", out, re.M))
expect = {"x0": "0x5", "x1": "0x7", "x2": "0xc", "pc": "0x4008000c"}
if regs != expect:
    print("expected", expect, "got", regs)
    sys.exit(1)
