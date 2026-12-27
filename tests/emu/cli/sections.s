// The ELF loader places every PT_LOAD segment at its physical address and zero-fills .bss.
// RUN: %mc -triple=aarch64-none-elf -filetype=obj %s -o %t.o
// RUN: %ld -T %tests/isa/common/link.ld %t.o -o %t.elf
// RUN: %emu --system %t.elf --semihosting | FileCheck %s
// CHECK: data ok
// CHECK-NEXT: bss ok
    .section .text.start, "ax"
    .globl  _start
_start:
    adr     x2, value               // .data at 0x40100000
    ldr     x3, [x2, #0]
    movz    x4, #0xbeef
    movk    x4, #0xdead, lsl #16
    subs    x5, x3, x4
    b.ne    fail
    adr     x1, data_ok
    movz    x0, #4
    hlt     #0xf000
    adr     x2, zeros               // .bss at 0x40140000
    ldr     x3, [x2, #0]
    ldr     x6, [x2, #4088]
    orr     x3, x3, x6
    cbnz    x3, fail
    adr     x1, bss_ok
    movz    x0, #4
    hlt     #0xf000
    movz    x7, #0
    b       done
fail:
    movz    x7, #1
done:
    adr     x1, block
    str     x7, [x1, #8]
    movz    x0, #0x18
    hlt     #0xf000
1:  b       1b

    .section .rodata, "a"
data_ok:
    .asciz  "data ok\n"
bss_ok:
    .asciz  "bss ok\n"

    .data
    .balign 8
value:
    .quad   0xdeadbeef
block:
    .quad   0x20026, 0

    .bss
    .balign 8
zeros:
    .zero   4096
