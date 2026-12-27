// Reset state matches QEMU: PSTATE = 0x400003c5 (Z set) and X0-X30 = 0 (docs/spec/platform.md §3).
// RUN: %mc -triple=aarch64-none-elf -filetype=obj %s -o %t.o
// RUN: %ld -T %tests/isa/common/link.ld %t.o -o %t.elf
// RUN: %emu --system %t.elf --semihosting | FileCheck %s
// CHECK: reset ok
    .section .text.start, "ax"
    .globl  _start
_start:
    b.ne    fail                    // Z must be set
    orr     x9, x0, x1
    orr     x9, x9, x2
    orr     x9, x9, x3
    orr     x9, x9, x29
    orr     x9, x9, x30
    cbnz    x9, fail
    adr     x1, ok
    movz    x0, #4
    hlt     #0xf000
fail:
    adr     x1, block
    movz    x0, #0x18
    hlt     #0xf000
1:  b       1b

    .section .rodata, "a"
ok:
    .asciz  "reset ok\n"
    .balign 8
block:
    .quad   0x20026, 0
