#!/usr/bin/env python3
"""Write tests/emu/trace/*.test: whole-program trace agreement with QEMU for selected ISA tests."""
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "tests", "emu", "trace")
PROGRAMS = ["mini/mini_branch", "int/dp_addsub_imm", "int/dp_logic_imm", "int/dp_bitfield", "int/dp_condcmp",
            "int/dp_mul", "int/br_cond", "int/br_indirect", "int/ls_pair", "int/ls_index", "int/ls_atomic"]

TEMPLATE = """# Whole-program trace of tests/isa/{prog}.s must match QEMU instruction by instruction (emu-04).
# RUN: %mc -triple=aarch64-none-elf -filetype=obj %tests/isa/common/crt_min.s -o %t.crt.o
# RUN: %mc -triple=aarch64-none-elf -mattr=+v9a -filetype=obj %tests/isa/{prog}.s -o %t.o
# RUN: %ld -T %tests/isa/common/link.ld %t.crt.o %t.o -o %t.elf
# RUN: %emu --system %t.elf --semihosting --trace-commit %t.log | FileCheck %s
# RUN: %qemu_trace %t.elf --emu-log %t.log
# CHECK: PASS
"""

os.makedirs(OUT, exist_ok=True)
for prog in PROGRAMS:
    with open(os.path.join(OUT, prog.split("/")[1] + ".test"), "w", newline="\n") as f:
        f.write(TEMPLATE.format(prog=prog))
print(f"gen_emu_trace: {len(PROGRAMS)} tests")
