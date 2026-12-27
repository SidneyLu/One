// Undefined instructions (EC 0x00, IL = 1, ELR = the instruction): a permanently undefined
// encoding, EL2 system registers and SMC (One-virt has no EL2/EL3), MRS SP_EL0 while SPSel = 0.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    adr     x20, record
u1: .inst   0x00000000              // UDF #0
    adr     x2, u1
    mov     x0, #1
    bl      check
u2: mrs     x5, sctlr_el2
    adr     x2, u2
    mov     x0, #2
    bl      check
u3: msr     hcr_el2, xzr
    adr     x2, u3
    mov     x0, #3
    bl      check
u4: smc     #0
    adr     x2, u4
    mov     x0, #4
    bl      check
    adr     x1, sp0_top
    msr     sp_el0, x1
    msr     spsel, #0
u5: mrs     x5, sp_el0
    msr     spsel, #1
    adr     x2, u5
    mov     x0, #5
    bl      check
    ldr     x1, [x20, #16]
    mov     x0, #6
    cmp     x1, #5
    b.ne    sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

check:                              // x0 = failure code, x2 = expected ELR
    ldr     x1, [x20]
    movz    x3, #0x0200, lsl #16
    cmp     x1, x3
    b.ne    sys_fail
    ldr     x1, [x20, #8]
    cmp     x1, x2
    b.ne    sys_fail
    ret

    .globl  sys_exc_handler
sys_exc_handler:
    adr     x2, record
    mrs     x3, esr_el1
    str     x3, [x2]
    ldr     x3, [x1, #248]
    str     x3, [x2, #8]
    add     x3, x3, #4
    str     x3, [x1, #248]
    ldr     x3, [x2, #16]
    add     x3, x3, #1
    str     x3, [x2, #16]
    ret

    .data
    .balign 8
record:                             // ESR, ELR, count
    .quad   0, 0, 0
    .balign 16
    .skip   256
sp0_top:
