#!/usr/bin/env python3
"""rtl-04: a tiny semihosting program under one-cpu-sim --difftest exits 0.

Build the simulator with `make -C arch/rtl DIFFTEST=1` (needs libemu). A placeholder CPU prints
ONE_UNIMPLEMENTED; a mismatch exits 3 (docs/spec/difftest.md §5).
"""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from onetest import config  # noqa: E402

ASM = """
    .section .text.start, "ax"
    .globl _start
_start:
    movz    x0, #1
    movz    x1, #2
    add     x2, x0, x1
    adr     x1, block
    movz    x0, #0x18
    hlt     #0xf000
1:  b       1b
    .section .rodata, "a"
    .balign 8
block:
    .quad   0x20026, 0
"""


def main():
    tools = config.Tools()
    sim = tools.one_cpu
    if not os.path.isfile(sim):
        print("one-cpu-sim: ONE_UNIMPLEMENTED")
        return 0
    tmp = tempfile.mkdtemp(prefix="difftest-")
    src, obj, elf, blob = (os.path.join(tmp, n) for n in ("t.s", "t.o", "t.elf", "t.bin"))
    with open(src, "w", newline="\n") as f:
        f.write(ASM)
    link = os.path.join(ROOT, "tests", "isa", "common", "link.ld")
    steps = [
        [tools.llvm_mc, "-triple=aarch64-none-elf", "-mattr=+v9a", "-filetype=obj", src, "-o", obj],
        [tools.ld_lld, "-T", link, obj, "-o", elf],
        [tools.llvm_objcopy, "-O", "binary", elf, blob],
    ]
    for cmd in steps:
        p = subprocess.run(cmd, capture_output=True, text=True)
        if p.returncode != 0:
            sys.stderr.write(p.stdout + p.stderr)
            return 1
    p = subprocess.run([sim, blob, "--difftest"], capture_output=True, text=True, timeout=60)
    sys.stdout.write(p.stdout)
    sys.stderr.write(p.stderr)
    return 0 if p.returncode == 0 else (p.returncode or 1)


if __name__ == "__main__":
    sys.exit(main())
