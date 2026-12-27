// Access flag faults (no hardware AF update): a 4 KB page and a 2 MB block with AF = 0 fault on
// first access (data abort EC 0x25, DFSC 0b001011 for level 3 and 0b001010 for level 2, WnR for
// the store); the handler sets AF, invalidates by VA and retries; later accesses do not fault.
// Only EC, WnR and DFSC of ESR_EL1 are checked.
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
    movz    x21, #0x4018, lsl #16   // page with AF = 0
    mov     x0, x21
    bl      sys_l3_entry
    ldr     x1, [x0]
    and     x1, x1, #0xfffffffffffffbff
    str     x1, [x0]
    adr     x2, l2                  // L2[3]: block at 0x40600000 with AF = 0
    ldr     x1, [x2, #24]
    and     x1, x1, #0xfffffffffffffbff
    str     x1, [x2, #24]
    movz    x22, #0x4060, lsl #16
    adr     x0, l1
    bl      sys_mmu_on
    adr     x20, record
    ldr     x3, [x21]               // faults once, then succeeds
    ldr     x1, [x20]
    movz    x2, #0x000b
    movk    x2, #0x9400, lsl #16
    mov     x0, #1
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x20, #8]
    mov     x0, #2
    cmp     x1, x21
    b.ne    sys_fail
    movz    x3, #0x7777
    str     x3, [x22, #16]          // block: store faults once, then succeeds
    ldr     x1, [x20]
    movz    x2, #0x004a
    movk    x2, #0x9400, lsl #16
    mov     x0, #3
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x20, #8]
    add     x2, x22, #16
    mov     x0, #4
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x4, [x22, #16]
    mov     x0, #5
    cmp     x4, x3
    b.ne    sys_fail
    ldr     x3, [x21, #8]
    str     x3, [x22, #32]
    ldr     x1, [x20, #16]
    mov     x0, #6
    cmp     x1, #2                  // two faults in total
    b.ne    sys_fail
    bl      sys_mmu_off
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

    .globl  sys_exc_handler
sys_exc_handler:
    stp     x29, x30, [sp, #-16]!
    mrs     x3, esr_el1
    lsr     x4, x3, #26
    cmp     x4, #0x25
    b.eq    1f
    mov     x0, #20
    b       sys_fail
1:  and     w3, w3, #0xfc00007f
    mrs     x5, far_el1
    adr     x2, record
    str     x3, [x2]
    str     x5, [x2, #8]
    ldr     x6, [x2, #16]
    add     x6, x6, #1
    str     x6, [x2, #16]
    movz    x6, #0x4020, lsl #16
    cmp     x5, x6
    b.hs    2f
    mov     x0, x5                  // in the first 2 MB: the L3 descriptor
    bl      sys_l3_entry
    b       3f
2:  ubfx    x6, x5, #21, #9         // otherwise the L2 block descriptor
    adr     x0, l2
    add     x0, x0, x6, lsl #3
3:  ldr     x1, [x0]
    orr     x1, x1, #0x400          // AF
    str     x1, [x0]
    dsb     ishst
    lsr     x5, x5, #12
    tlbi    vaae1, x5
    dsb     ish
    isb
    ldp     x29, x30, [sp], #16
    ret                             // ELR unchanged: the access is retried

    .data
    .balign 8
record:                             // ESR (EC, WnR, DFSC), FAR, count
    .quad   0, 0, 0

    .bss
    .balign 4096
l1: .skip   4096
l2: .skip   4096
l3: .skip   4096
