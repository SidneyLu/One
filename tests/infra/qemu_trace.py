"""qemu-trace: QEMU single-step log -> commit log, and detection of the first mismatch."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from onetest import config  # noqa: E402

PROGRAM = """
    .text
    .globl _start
_start:
    movz    x0, #5
    movz    x1, #7
    add     x2, x0, x1
    subs    x3, x2, #12
    b.ne    1f
    movz    x4, #1
1:  adr     x1, blk
    movz    x0, #0x18
    hlt     #0xf000
    .balign 8
blk: .quad 0x20026, 0
"""

tools = config.Tools()
tmp = tempfile.mkdtemp(prefix="qtrace-")
src, obj, elf = (os.path.join(tmp, n) for n in ("p.s", "p.o", "p.elf"))
with open(src, "w") as f:
    f.write(PROGRAM)
subprocess.check_call([tools.llvm_mc, "-triple=aarch64-none-elf", "-filetype=obj", src, "-o", obj])
subprocess.check_call([tools.ld_lld, "-Ttext=0x40080000", "-e", "_start", obj, "-o", elf])
trace = [sys.executable, os.path.join(ROOT, "tools", "qemu-trace"), elf]
lines = subprocess.run(trace, capture_output=True, text=True, check=True).stdout.splitlines()
expect = [
    "0000000040080000 d28000a0 x0=0000000000000005",
    "0000000040080004 d28000e1 x1=0000000000000007",
    "0000000040080008 8b010002 x2=000000000000000c",
    "000000004008000c f1003043 nzcv=6",
]
assert lines[:4] == expect, "unexpected trace:\n" + "\n".join(lines[:6])

log = os.path.join(tmp, "emu.log")
with open(log, "w") as f:
    f.write("\n".join(lines) + "\n")
p = subprocess.run(trace + ["--emu-log", log], capture_output=True, text=True)
assert p.returncode == 0 and "match" in p.stdout, p.stdout + p.stderr

with open(log, "w") as f:
    f.write("\n".join(lines).replace("x2=000000000000000c", "x2=000000000000000d") + "\n")
p = subprocess.run(trace + ["--emu-log", log], capture_output=True, text=True)
assert p.returncode == 1 and "first mismatch at instruction #2" in p.stdout, p.stdout + p.stderr
print(f"qemu-trace: {len(lines)} commits, mismatch detection ok")
