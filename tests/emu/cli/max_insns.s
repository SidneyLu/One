// --max-insns stops a runaway program with exit code 124.
// RUN: %mc -triple=aarch64-none-elf -filetype=obj %s -o %t.o
// RUN: %ld -T %tests/isa/common/link.ld %t.o -o %t.elf
// RUN: %emu --system %t.elf --max-insns 1000; test $? -eq 124
    .section .text.start, "ax"
    .globl  _start
_start:
    b       _start
