// TTBR1: a higher-half alias of RAM (VA 0xffffff8000000000 -> PA 0x40000000, T1SZ = 25, EPD1 = 0).
// Data written through one alias reads back through the other, code runs at the high alias,
// AT translates the high alias, and a VA outside both ranges does not translate.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    adr     x0, l1
    adr     x1, l2
    adr     x2, l3
    bl      sys_mmu_build
    adr     x3, l1_high             // L1[0] of TTBR1: 1 GB block -> PA 0x40000000
    movz    x4, #0x0701
    movk    x4, #0x4000, lsl #16
    movk    x4, #0x0040, lsl #48
    str     x4, [x3]
    movz    x1, #0x00ff
    movk    x1, #0x0044, lsl #16
    msr     mair_el1, x1
    movz    x1, #0x3519
    movk    x1, #0xb519, lsl #16    // default TCR with EPD1 = 0
    movk    x1, #0x0001, lsl #32
    msr     tcr_el1, x1
    adr     x0, l1
    msr     ttbr0_el1, x0
    msr     ttbr1_el1, x3
    isb
    bl      sys_mmu_enable
    movz    x19, #0xff80, lsl #32   // 0xffffff8000000000
    movk    x19, #0xffff, lsl #48
    movz    x5, #0x4000, lsl #16
    adr     x2, cell
    sub     x4, x2, x5
    add     x4, x4, x19             // high alias of cell
    movz    x3, #0xabcd
    str     x3, [x2]
    ldr     x6, [x4]
    mov     x0, #1
    cmp     x6, x3
    b.ne    sys_fail
    movz    x3, #0x5678
    str     x3, [x4]
    ldr     x6, [x2]
    mov     x0, #2
    cmp     x6, x3
    b.ne    sys_fail
    adr     x7, high_code
    sub     x7, x7, x5
    add     x7, x7, x19
    blr     x7                      // returns the PC it saw in x0
    mov     x0, x0
    cmp     x0, x19
    mov     x0, #3
    b.lo    sys_fail
    at      s1e1r, x4
    isb
    mrs     x1, par_el1
    mov     x0, #4
    tbnz    x1, #0, sys_fail
    and     x1, x1, #0xfffffffff000
    and     x8, x2, #0xfffffffffffff000
    mov     x0, #5
    cmp     x1, x8
    b.ne    sys_fail
    movz    x2, #0x0100, lsl #48    // neither TTBR0 nor TTBR1 range
    at      s1e1r, x2
    isb
    mrs     x1, par_el1
    mov     x0, #6
    tbz     x1, #0, sys_fail
    bl      sys_mmu_off
    msr     ttbr1_el1, xzr
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

high_code:
    adr     x0, high_code
    ret

    .data
    .balign 8
cell:
    .quad   0

    .bss
    .balign 4096
l1: .skip   4096
l2: .skip   4096
l3: .skip   4096
l1_high:
    .skip   4096
