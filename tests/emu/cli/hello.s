// SYS_WRITE0 prints a NUL-terminated string to stdout.
// RUN: %mc -triple=aarch64-none-elf -filetype=obj %s -o %t.o
// RUN: %ld -T %tests/isa/common/link.ld %t.o -o %t.elf
// RUN: %emu --system %t.elf --semihosting | FileCheck %s
// CHECK: Hello from one-emu
// CHECK-NEXT: second line
    .section .text.start, "ax"
    .globl  _start
_start:
    adr     x1, msg
    movz    x0, #4
    hlt     #0xf000
    adr     x1, msg2
    movz    x0, #4
    hlt     #0xf000
    adr     x1, block
    movz    x0, #0x18
    hlt     #0xf000
1:  b       1b

    .section .rodata, "a"
msg:
    .asciz  "Hello from one-emu\n"
msg2:
    .asciz  "second line\n"
    .balign 8
block:
    .quad   0x20026, 0
