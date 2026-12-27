// --trace-commit writes docs/spec/difftest.md §2 lines, identical to QEMU's trace.
// RUN: %mc -triple=aarch64-none-elf -filetype=obj %s -o %t.o
// RUN: %ld -T %tests/isa/common/link.ld %t.o -o %t.elf
// RUN: %emu --system %t.elf --semihosting --trace-commit %t.log
// RUN: FileCheck %s < %t.log
// RUN: %qemu_trace %t.elf --emu-log %t.log
// CHECK: 0000000040080000 d28000a0 x0=0000000000000005
// CHECK-NEXT: 0000000040080004 d28000e1 x1=0000000000000007
// CHECK-NEXT: 0000000040080008 8b010002 x2=000000000000000c
// CHECK-NEXT: 000000004008000c f1003043 nzcv=6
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
