// GICv2 registers: TYPER, enable/disable, priority, targets, configuration, software pending
// and clearing, polling GICC_IAR (1023 when nothing is pending), priority masking with
// GICC_PMR, and a software-pended SPI delivered as an IRQ.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    bl      sys_gic_init
    movz    x19, #0x0800, lsl #16   // GICD
    movz    x20, #0x0801, lsl #16   // GICC
    ldr     w1, [x19, #4]           // TYPER.ITLinesNumber >= 2
    and     w1, w1, #31
    mov     x0, #1
    cmp     w1, #2
    b.lo    sys_fail
    mov     w2, #0x100              // INTID 40 = bit 8 of the second word
    str     w2, [x19, #0x104]       // ISENABLER1
    ldr     w1, [x19, #0x104]
    mov     x0, #2
    tst     w1, w2
    b.eq    sys_fail
    str     w2, [x19, #0x184]       // ICENABLER1
    ldr     w1, [x19, #0x104]
    mov     x0, #3
    tst     w1, w2
    b.ne    sys_fail
    str     w2, [x19, #0x104]
    ldr     w1, [x19, #0x428]       // IPRIORITYR10: INTIDs 40-43, one byte each
    and     w1, w1, #0xffffff00
    mov     w5, #0xa0
    orr     w1, w1, w5
    str     w1, [x19, #0x428]
    ldr     w1, [x19, #0x428]
    and     w1, w1, #0xff
    mov     x0, #4
    cmp     w1, #0xa0
    b.ne    sys_fail
    ldr     w1, [x19, #0x828]       // ITARGETSR10: INTID 40 -> CPU 0 (RAZ/WI on one CPU)
    orr     w1, w1, #1
    str     w1, [x19, #0x828]
    ldr     w1, [x19, #0xc08]       // ICFGR2: INTID 40 edge-triggered (bit 17)
    orr     w1, w1, #0x20000
    str     w1, [x19, #0xc08]
    ldr     w1, [x19, #0xc08]
    mov     x0, #6
    tbz     w1, #17, sys_fail
    ldr     w1, [x20, #12]          // nothing pending: spurious 1023
    mov     x0, #7
    cmp     w1, #1023
    b.ne    sys_fail
    str     w2, [x19, #0x204]       // ISPENDR1: pend INTID 40 (IRQs stay masked)
    ldr     w1, [x19, #0x204]
    mov     x0, #8
    tst     w1, w2
    b.eq    sys_fail
    mov     w1, #0x90               // PMR below the priority: not signalled
    str     w1, [x20, #4]
    ldr     w1, [x20, #12]
    mov     x0, #9
    cmp     w1, #1023
    b.ne    sys_fail
    mov     w1, #0xff
    str     w1, [x20, #4]
    ldr     w3, [x20, #12]          // acknowledge
    and     w1, w3, #0x3ff
    mov     x0, #10
    cmp     w1, #40
    b.ne    sys_fail
    str     w3, [x20, #16]          // EOIR
    ldr     w1, [x20, #12]
    mov     x0, #11
    cmp     w1, #1023
    b.ne    sys_fail
    mov     w4, #0x200              // INTID 41 (disabled): pend, then clear
    str     w4, [x19, #0x204]
    ldr     w1, [x19, #0x204]
    mov     x0, #12
    tst     w1, w4
    b.eq    sys_fail
    str     w4, [x19, #0x284]       // ICPENDR1
    ldr     w1, [x19, #0x204]
    mov     x0, #13
    tst     w1, w4
    b.ne    sys_fail
    ldr     w1, [x19, #0x828]       // INTID 42 -> CPU 0, enabled, pended: taken as an IRQ
    orr     w1, w1, #0x10000
    str     w1, [x19, #0x828]
    mov     x0, #42
    bl      sys_gic_enable
    mov     w4, #0x400
    str     w4, [x19, #0x204]
    adr     x21, record
    msr     daifclr, #2
    movz    x3, #0x0100, lsl #16
1:  ldr     x1, [x21]
    cbnz    x1, 2f
    subs    x3, x3, #1
    b.ne    1b
2:  msr     daifset, #2
    ldr     x1, [x21]
    mov     x0, #14
    cmp     x1, #1
    b.ne    sys_fail
    ldr     x1, [x21, #8]
    mov     x0, #15
    cmp     x1, #42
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
