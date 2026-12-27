// BRK: ESR_EL1 = EC 0x3C | IL | imm16 and ELR_EL1 = the BRK itself (the handler steps over it).
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    adr     x20, record
brk_1:
    brk     #0x42
    ldr     x1, [x20]
    movz    x2, #0x0042
    movk    x2, #0xf200, lsl #16
    mov     x0, #1
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x20, #8]
    adr     x2, brk_1
    mov     x0, #2
    cmp     x1, x2
    b.ne    sys_fail
brk_2:
    brk     #0
    ldr     x1, [x20]
    movz    x2, #0xf200, lsl #16
    mov     x0, #3
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x20, #8]
    adr     x2, brk_2
    mov     x0, #4
    cmp     x1, x2
    b.ne    sys_fail
    brk     #0xffff
    ldr     x1, [x20]
    movz    x2, #0xffff
    movk    x2, #0xf200, lsl #16
    mov     x0, #5
    cmp     x1, x2
    b.ne    sys_fail
    ldr     x1, [x20, #16]
    mov     x0, #6
    cmp     x1, #3
    b.ne    sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

    .globl  sys_exc_handler
sys_exc_handler:
    adr     x2, record
    mrs     x3, esr_el1
    str     x3, [x2]
    ldr     x3, [x1, #248]          // saved ELR
    str     x3, [x2, #8]
    add     x3, x3, #4              // continue after the BRK
    str     x3, [x1, #248]
    ldr     x3, [x2, #16]
    add     x3, x3, #1
    str     x3, [x2, #16]
    ret

    .data
    .balign 8
record:                             // ESR, ELR, count
    .quad   0, 0, 0
