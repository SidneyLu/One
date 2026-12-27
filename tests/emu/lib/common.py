"""Helpers shared by the emu/lib scripts (not a test itself: the script format only runs files
listed by onetest.json suffixes, and this module is imported by them)."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from onetest import config  # noqa: E402

PROGRAM = """
    .section .text.start, "ax"
    .globl  _start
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
2:  b       2b
    .balign 8
blk:
    .quad   0x20026, 0
"""

REF_MODE = os.environ.get("ONE_REF_MODE") == "1"
TOOLS = config.Tools()


def unimplemented(what):
    print(f"{what}: ONE_UNIMPLEMENTED")
    sys.exit(0)


def build_program():
    tmp = tempfile.mkdtemp(prefix="emu-lib-")
    src, obj, elf, binf = (os.path.join(tmp, n) for n in ("p.s", "p.o", "p.elf", "p.bin"))
    with open(src, "w") as f:
        f.write(PROGRAM)
    subprocess.check_call([TOOLS.llvm_mc, "-triple=aarch64-none-elf", "-filetype=obj", src, "-o", obj])
    subprocess.check_call([TOOLS.ld_lld, "-T", os.path.join(ROOT, "tests", "isa", "common", "link.ld"), obj, "-o", elf])
    subprocess.check_call([TOOLS.llvm_objcopy, "-O", "binary", elf, binf])
    return tmp, elf, binf


def emu_implemented():
    return config.probe_implemented([TOOLS.one_emu, "--version"])
