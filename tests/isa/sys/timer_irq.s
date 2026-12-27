// EL1 physical timer through the GIC: CNTP_TVAL/CVAL/CTL, ISTATUS, PPI 30 taken as an IRQ
// (vector entry 5) with GICC_IAR/EOIR, IMASK keeping the interrupt quiet while ISTATUS is set,
// and TVAL reading CVAL - CNTPCT.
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
    mov     x1, #1000               // 1) TVAL
    msr     cntp_tval_el0, x1
    mov     x1, #1                  // ENABLE
    msr     cntp_ctl_el0, x1
    isb
    mov     x1, #1
    bl      wait_irq
    ldr     x1, [x20, #8]
    mov     x0, #2
    cmp     x1, #30                 // INTID
    b.ne    sys_fail
    ldr     x1, [x20, #16]
    mov     x0, #3
    cmp     x1, #5                  // CTL in the handler: ENABLE | ISTATUS
    b.ne    sys_fail
    ldr     x1, [x20, #24]
    mov     x0, #4
    tbnz    x1, #63, sys_fail       // CNTPCT >= CVAL when the interrupt arrived
    mrs     x1, cntpct_el0          // 2) CVAL
    add     x1, x1, #500
    msr     cntp_cval_el0, x1
    mov     x1, #1
    msr     cntp_ctl_el0, x1
    isb
    mov     x1, #2
    bl      wait_irq
    ldr     x1, [x20, #8]
    mov     x0, #5
    cmp     x1, #30
    b.ne    sys_fail
    mrs     x1, cntpct_el0          // 3) IMASK: the condition holds, no interrupt
    msr     cntp_cval_el0, x1
    mov     x1, #3                  // ENABLE | IMASK
    msr     cntp_ctl_el0, x1
    isb
    msr     daifclr, #2
    mov     x2, #4000
1:  subs    x2, x2, #1
    b.ne    1b
    msr     daifset, #2
    mrs     x1, cntp_ctl_el0
    mov     x0, #6
    cmp     x1, #7                  // ENABLE | IMASK | ISTATUS
    b.ne    sys_fail
    ldr     x1, [x20]
    mov     x0, #7
    cmp     x1, #2
    b.ne    sys_fail
    mrs     x1, cntp_tval_el0       // expired: TVAL = CVAL - CNTPCT is negative
    mov     x0, #8
    tbz     x1, #31, sys_fail
    mrs     x1, cntpct_el0          // TVAL counts down from a future CVAL
    movz    x2, #0x1000, lsl #16
    add     x1, x1, x2
    msr     cntp_cval_el0, x1
    mrs     x1, cntp_tval_el0
    mov     x0, #9
    tbnz    x1, #31, sys_fail
    cmp     x1, x2
    b.hi    sys_fail
    msr     cntp_ctl_el0, xzr
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

wait_irq:                           // x1 = interrupt count to wait for
    msr     daifclr, #2
    movz    x3, #0x0400, lsl #16
1:  ldr     x2, [x20]
    cmp     x2, x1
    b.hs    2f
    subs    x3, x3, #1
    b.ne    1b
    msr     daifset, #2
    mov     x0, #1                  // timeout
    b       sys_fail
2:  msr     daifset, #2
    ret

    .globl  sys_exc_handler
sys_exc_handler:
    cmp     x0, #5
    b.eq    1f
    mov     x0, #20                 // not an IRQ
    b       sys_fail
1:  movz    x2, #0x0801, lsl #16
    ldr     w3, [x2, #12]           // GICC_IAR
    and     w4, w3, #0x3ff
    adr     x5, record
    str     x4, [x5, #8]
    mrs     x6, cntp_ctl_el0
    str     x6, [x5, #16]
    mrs     x6, cntpct_el0
    mrs     x7, cntp_cval_el0
    sub     x6, x6, x7
    str     x6, [x5, #24]
    mov     x6, #2                  // disable and mask: the line drops
    msr     cntp_ctl_el0, x6
    isb
    str     w3, [x2, #16]           // GICC_EOIR
    ldr     x6, [x5]
    add     x6, x6, #1
    str     x6, [x5]
    ret

    .data
    .balign 8
record:                             // count, INTID, CTL, CNTPCT - CVAL
    .quad   0, 0, 0, 0
