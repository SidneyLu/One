// ERET to EL0 and back: SPSR_EL1/ELR_EL1/SP_EL0 select the target, EL0 computes and calls SVC
// (lower-EL entry, ESR EC 0x15, SPSR = EL0t), EL1 registers are undefined at EL0 (EC 0x00 from a
// lower EL), TPIDR_EL0 is writable and TPIDRRO_EL0 readable at EL0, and the handler returns to EL1
// by rewriting the saved ELR and SPSR.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    movz    x0, #0xbeef
    msr     tpidrro_el0, x0
    msr     tpidr_el0, xzr
    isb
    adr     x20, record
    adr     x0, el0_stack_top
    msr     sp_el0, x0
    adr     x0, el0_code
    msr     elr_el1, x0
    msr     spsr_el1, xzr           // EL0t, NZCV = 0, interrupts unmasked
    movz    x19, #0x1111
    eret
back_in_el1:
    mrs     x1, currentel
    mov     x0, #1
    cmp     x1, #4
    b.ne    sys_fail
    ldr     x1, [x20]               // value computed at EL0
    mov     x0, #2
    cmp     x1, #55
    b.ne    sys_fail
    ldr     x1, [x20, #8]           // ESR of the SVC
    movz    x2, #0x0007
    movk    x2, #0x5600, lsl #16
    mov     x0, #3
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x20, #16]          // entry index of the SVC
    mov     x0, #4
    cmp     x1, #8
    b.ne    sys_fail
    ldr     x1, [x20, #24]          // SPSR of the SVC: EL0t with Z and C set by EL0
    movz    x2, #0x6000, lsl #16
    mov     x0, #5
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x20, #32]          // ESR of the MRS TPIDR_EL1 attempt
    movz    x2, #0x0200, lsl #16
    mov     x0, #6
    cmp     x1, x2
    b.ne    sys_fail
    mrs     x1, tpidr_el0
    movz    x2, #0xbef0
    mov     x0, #7
    cmp     x1, x2
    b.ne    sys_fail
    movz    x2, #0x1111
    mov     x0, #8
    cmp     x19, x2
    b.ne    sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

    .globl  sys_exc_handler
sys_exc_handler:
    adr     x2, record
    mrs     x3, esr_el1
    lsr     x4, x3, #26
    cmp     x4, #0x15
    b.eq    1f
    str     x3, [x2, #32]           // MRS TPIDR_EL1 at EL0: skip it
    ldr     x3, [x1, #248]
    add     x3, x3, #4
    str     x3, [x1, #248]
    ret
1:  str     x3, [x2, #8]            // SVC #7: record and return to EL1
    str     x0, [x2, #16]
    mrs     x3, spsr_el1
    str     x3, [x2, #24]
    ldr     x3, [x1]                // saved x0 = the EL0 result
    str     x3, [x2]
    adr     x3, back_in_el1
    str     x3, [x1, #248]
    mov     x3, #0x3c5
    str     x3, [x1, #256]
    ret

el0_code:                           // runs at EL0
    mov     x0, #0
    mov     x1, #1
1:  add     x0, x0, x1
    add     x1, x1, #1
    cmp     x1, #10
    b.le    1b
    mrs     x2, tpidrro_el0
    add     x2, x2, #1
    msr     tpidr_el0, x2
    mrs     x3, tpidr_el1           // undefined at EL0
    stp     x0, x1, [sp, #-16]!
    ldp     x0, x1, [sp], #16
    cmp     x0, x0                  // Z = C = 1
    svc     #7
    b       .

    .data
    .balign 8
record:                             // result, SVC ESR, index, SPSR, MRS ESR
    .quad   0, 0, 0, 0, 0
    .balign 16
    .skip   512
el0_stack_top:
