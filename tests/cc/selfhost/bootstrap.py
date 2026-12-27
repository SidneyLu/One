#!/usr/bin/env python3
"""tc-14: one-cc itself can turn a OneC program into assembly.

The placeholder one-cc prints ONE_UNIMPLEMENTED and exits 99; the runner then
marks this test TODO. Once your driver is real, `one-cc -S` must emit the
`main` label. A three-stage bootstrap (stage2 identical to stage3) is the
check you add on top of this gate.
"""
import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
SRC = os.path.join(os.path.dirname(__file__), "sample.c")
ONE_CC = os.path.join(ROOT, "build", "toolchain", "bin", "one-cc")

if not (os.path.isfile(ONE_CC) and os.access(ONE_CC, os.X_OK)):
    print("one-cc: ONE_UNIMPLEMENTED (not built)")
    sys.exit(0)

p = subprocess.run([ONE_CC, "-S", "-O0", "--target=aarch64-none-elf", "-ffreestanding", SRC, "-o", "-"],
                   capture_output=True, text=True)
out = p.stdout + p.stderr
if "ONE_UNIMPLEMENTED" in out or p.returncode == 99:
    sys.stdout.write(out if out.strip() else "one-cc: ONE_UNIMPLEMENTED\n")
    sys.exit(0)
sys.stdout.write(out)
if p.returncode != 0 or "main:" not in p.stdout:
    sys.exit(p.returncode or 1)
