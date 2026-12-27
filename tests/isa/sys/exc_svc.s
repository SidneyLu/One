// SVC at EL1: vector entry (current EL, SP_ELx, synchronous), ESR_EL1 = EC 0x15 | IL | imm16,
// ELR_EL1 = the following instruction, SPSR_EL1 = PSTATE at the call, registers preserved,
// and a value returned to the caller through the saved x0.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    adr     x20, record
    movz    x19, #0x5a5a
    cmp     x0, x0                  // NZCV = 0110
    svc     #0x1234
after_first:
    ldr     x1, [x20]
    mov     x0, #1
    cmp     x1, #4                  // entry index
    b.ne    sys_fail
    ldr     x1, [x20, #8]
    movz    x2, #0x1234
    movk    x2, #0x5600, lsl #16
    mov     x0, #2
    cmp     x1, x2                  // ESR
    b.ne    sys_fail
    ldr     x1, [x20, #16]
    adr     x2, after_first
    mov     x0, #3
    cmp     x1, x2                  // ELR
    b.ne    sys_fail
    ldr     x1, [x20, #24]
    movz    x2, #0x03c5
    movk    x2, #0x6000, lsl #16
    mov     x0, #4
    cmp     x1, x2                  // SPSR: NZCV 0110, DAIF masked, EL1h
    b.ne    sys_fail
    movz    x2, #0x5a5a
    mov     x0, #5
    cmp     x19, x2
    b.ne    sys_fail
    mov     x0, #0
    svc     #0                      // the handler answers 77 in x0
    mov     x1, x0
    mov     x0, #6
    cmp     x1, #77
    b.ne    sys_fail
    ldr     x1, [x20, #8]
    movz    x2, #0x5600, lsl #16
    mov     x0, #7
    cmp     x1, x2
    b.ne    sys_fail
    svc     #0xffff
    ldr     x1, [x20, #8]
    movz    x2, #0xffff
    movk    x2, #0x5600, lsl #16
    mov     x0, #8
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x20, #32]
    mov     x0, #9
    cmp     x1, #3                  // number of exceptions
    b.ne    sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

    .globl  sys_exc_handler
sys_exc_handler:                    // x0 = entry index, x1 = frame
    adr     x2, record
    str     x0, [x2]
    mrs     x3, esr_el1
    str     x3, [x2, #8]
    mrs     x4, elr_el1
    str     x4, [x2, #16]
    mrs     x4, spsr_el1
    str     x4, [x2, #24]
    ldr     x4, [x2, #32]
    add     x4, x4, #1
    str     x4, [x2, #32]
    and     x3, x3, #0xffff
    cbnz    x3, 1f
    mov     x4, #77
    str     x4, [x1]                // saved x0
1:  ret

    .data
    .balign 8
record:                             // index, ESR, ELR, SPSR, count
    .quad   0, 0, 0, 0, 0
