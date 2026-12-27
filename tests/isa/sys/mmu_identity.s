// MMU on with identity tables (sys_mmu_build): execution continues, RAM works through a 4 KB page
// and a 2 MB block, MMIO (the UART) works through the device block, AT S1E1R returns the same
// address with the Normal attribute, an unmapped VA reports a level 1 translation fault, and the
// MMU turns off again.
// ONETEST-OUTPUT: uart through the mmu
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
    adr     x0, l1
    bl      sys_mmu_on
    mrs     x1, sctlr_el1
    mov     x0, #1
    tbz     x1, #0, sys_fail
    adr     x2, cell                // a 4 KB page
    movz    x3, #0x1234
    str     x3, [x2]
    ldr     x4, [x2]
    mov     x0, #2
    cmp     x3, x4
    b.ne    sys_fail
    movz    x2, #0x4100, lsl #16    // a 2 MB block
    movz    x3, #0x5678
    str     x3, [x2]
    ldr     x4, [x2]
    mov     x0, #3
    cmp     x3, x4
    b.ne    sys_fail
    movz    x19, #0x0900, lsl #16   // the UART through the device block
    adr     x20, message
1:  ldrb    w2, [x20], #1
    cbz     w2, 3f
2:  ldr     w1, [x19, #0x18]
    tbnz    w1, #5, 2b
    str     w2, [x19]
    b       1b
3:  adr     x2, cell
    at      s1e1r, x2
    isb
    mrs     x1, par_el1
    mov     x0, #4
    tbnz    x1, #0, sys_fail        // F
    and     x5, x1, #0xfffffffff000
    and     x6, x2, #0xfffffffffffff000
    mov     x0, #5
    cmp     x5, x6
    b.ne    sys_fail
    lsr     x7, x1, #56
    mov     x0, #6
    cmp     x7, #0xff               // ATTR: Normal write-back
    b.ne    sys_fail
    movz    x2, #0x8000, lsl #16    // L1[2] is invalid
    at      s1e1r, x2
    isb
    mrs     x1, par_el1
    and     x1, x1, #0x7f
    mov     x0, #7
    cmp     x1, #0x0b               // F | translation fault, level 1
    b.ne    sys_fail
    bl      sys_mmu_off
    mrs     x1, sctlr_el1
    mov     x0, #8
    tbnz    x1, #0, sys_fail
    adr     x2, cell
    ldr     x4, [x2]
    movz    x5, #0x1234
    mov     x0, #9
    cmp     x4, x5
    b.ne    sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

    .section .rodata
message:
    .asciz  "uart through the mmu\n"

    .data
    .balign 8
cell:
    .quad   0

    .bss
    .balign 4096
l1: .skip   4096
l2: .skip   4096
l3: .skip   4096
