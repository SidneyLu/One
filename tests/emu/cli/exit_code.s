// SYS_EXIT's subcode becomes the process exit code.
// RUN: %mc -triple=aarch64-none-elf -filetype=obj %s -o %t.o
// RUN: %ld -T %tests/isa/common/link.ld %t.o -o %t.elf
// RUN: %emu --system %t.elf --semihosting; test $? -eq 42
    .section .text.start, "ax"
    .globl  _start
_start:
    adr     x1, block
    movz    x0, #0x18
    hlt     #0xf000
1:  b       1b

    .section .rodata, "a"
    .balign 8
block:
    .quad   0x20026, 42
