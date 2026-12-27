// WFI wakes up on a pending interrupt even while PSTATE.I masks it; the GIC shows the timer PPI
// pending, and unmasking then takes the IRQ.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    bl      sys_gic_init
    mov     x0, #30
    bl      sys_gic_enable
    adr     x20, record
    mov     x1, #2000
    msr     cntp_tval_el0, x1
    mov     x1, #1
    msr     cntp_ctl_el0, x1
    isb
    mov     x21, #0
    movz    x22, #0x0001, lsl #16
1:  wfi
    add     x21, x21, #1
    mrs     x1, cntp_ctl_el0
    tbnz    x1, #2, 2f              // ISTATUS
    cmp     x21, x22
    b.lo    1b
    mov     x0, #1
    b       sys_fail
2:  movz    x2, #0x0800, lsl #16
    ldr     w1, [x2, #0x200]        // GICD_ISPENDR0: PPI 30 pending
    mov     x0, #2
    tbz     w1, #30, sys_fail
    ldr     x1, [x20]
    mov     x0, #3
    cbnz    x1, sys_fail            // nothing taken while masked
    msr     daifclr, #2
    movz    x3, #0x0100, lsl #16
3:  ldr     x1, [x20]
    cbnz    x1, 4f
    subs    x3, x3, #1
    b.ne    3b
4:  msr     daifset, #2
    ldr     x1, [x20]
    mov     x0, #4
    cmp     x1, #1
    b.ne    sys_fail
    ldr     x1, [x20, #8]
    mov     x0, #5
    cmp     x1, #30
    b.ne    sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

    .globl  sys_exc_handler
sys_exc_handler:
    cmp     x0, #5
    b.eq    1f
    mov     x0, #20
    b       sys_fail
1:  movz    x2, #0x0801, lsl #16
    ldr     w3, [x2, #12]
    and     w4, w3, #0x3ff
    msr     cntp_ctl_el0, xzr       // the line drops
    isb
    str     w3, [x2, #16]
    adr     x5, record
    str     x4, [x5, #8]
    ldr     x6, [x5]
    add     x6, x6, #1
    str     x6, [x5]
    ret

    .data
    .balign 8
record:                             // count, INTID
    .quad   0, 0
