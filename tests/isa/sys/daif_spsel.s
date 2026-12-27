// PSTATE access: MSR DAIFSet/DAIFClr/DAIF, MRS/MSR NZCV, MSR SPSel #imm and the SP it selects,
// SP_EL0 accessible as a register only while SPSel = 1.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    msr     daifclr, #0xf
    mrs     x1, daif
    mov     x0, #1
    cbnz    x1, sys_fail
    msr     daifset, #2             // I
    mrs     x1, daif
    mov     x0, #2
    cmp     x1, #0x80
    b.ne    sys_fail
    msr     daifset, #9             // D, F
    mrs     x1, daif
    mov     x0, #3
    cmp     x1, #0x2c0
    b.ne    sys_fail
    msr     daifclr, #8
    mrs     x1, daif
    mov     x0, #4
    cmp     x1, #0xc0
    b.ne    sys_fail
    mov     x2, #0x100              // A only
    msr     daif, x2
    mrs     x1, daif
    mov     x0, #5
    cmp     x1, x2
    b.ne    sys_fail
    msr     daifset, #0xf
    mrs     x1, daif
    mov     x0, #6
    cmp     x1, #0x3c0
    b.ne    sys_fail
    movz    x2, #0x9000, lsl #16    // N and V
    msr     nzcv, x2
    b.lt    8f                      // N == V: LT is false
    b.vc    8f
    b.pl    8f
    b.eq    8f
    mrs     x1, nzcv
    mov     x0, #7
    cmp     x1, x2
    b.ne    sys_fail
    adr     x2, sp0_top
    msr     sp_el0, x2
    mov     x3, sp
    msr     spsel, #0
    mov     x1, sp
    mrs     x4, spsel
    msr     spsel, #1
    mov     x0, #9
    cmp     x1, x2
    b.ne    sys_fail
    mov     x0, #10
    cbnz    x4, sys_fail
    mov     x1, sp
    mov     x0, #11
    cmp     x1, x3
    b.ne    sys_fail
    mrs     x1, spsel
    mov     x0, #12
    cmp     x1, #1
    b.ne    sys_fail
    msr     spsel, #0               // push and pop on SP_EL0
    movz    x5, #0x77
    str     x5, [sp, #-16]!
    msr     spsel, #1
    mrs     x1, sp_el0
    sub     x2, x2, #16
    mov     x0, #13
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x2]
    mov     x0, #14
    cmp     x1, #0x77
    b.ne    sys_fail
    msr     spsel, #0
    mrs     x1, sp_el0              // undefined while SPSel = 0
    msr     spsel, #1
    adr     x1, count
    ldr     x1, [x1]
    mov     x0, #15
    cmp     x1, #1
    b.ne    sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret
8:  mov     x0, #8
    b       sys_fail

    .globl  sys_exc_handler
sys_exc_handler:
    mov     x5, x0
    mrs     x3, esr_el1
    mov     x0, #16
    cbnz    x3, 1f                  // only EC 0x00 with IL is expected
    b       sys_fail
1:  movz    x4, #0x0200, lsl #16
    cmp     x3, x4
    b.ne    sys_fail
    mov     x0, #17
    cmp     x5, #0                  // taken with SPSel = 0: current EL with SP_EL0
    b.ne    sys_fail
    adr     x2, count
    ldr     x3, [x2]
    add     x3, x3, #1
    str     x3, [x2]
    ldr     x3, [x1, #248]
    add     x3, x3, #4
    str     x3, [x1, #248]
    ret

    .data
    .balign 8
count:
    .quad   0
    .balign 16
    .skip   256
sp0_top:
