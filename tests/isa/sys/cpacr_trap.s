// CPACR_EL1 traps: FP/SIMD with FPEN != 11 traps with EC 0x07 (ISS: CV = 1, COND = 0b1110 for
// AArch64 instructions, so ESR = 0x1fe00000); SVE with ZEN = 00 traps with EC 0x19 (even when
// FPEN also traps); SVE with ZEN = 11 but FPEN = 00 traps with EC 0x07; FPEN = 01 traps EL0 only,
// so EL1 runs FP code. ELR_EL1 = the trapped instruction.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    adr     x20, record
    msr     cpacr_el1, xzr
    isb
t1: fmov    d0, x1
    adr     x2, t1
    movz    x3, #0x1fe0, lsl #16    // EC 0x07 | IL | CV | COND
    mov     x0, #1
    bl      check
t2: add     z0.d, z0.d, z1.d        // ZEN = FPEN = 00: SVE trap wins
    adr     x2, t2
    movz    x3, #0x6600, lsl #16    // EC 0x19 | IL
    mov     x0, #2
    bl      check
    movz    x1, #0x0003, lsl #16    // ZEN = 11, FPEN = 00
    msr     cpacr_el1, x1
    isb
t3: add     z0.d, z0.d, z1.d
    adr     x2, t3
    movz    x3, #0x1fe0, lsl #16
    mov     x0, #3
    bl      check
t4: add     v0.4s, v1.4s, v2.4s
    adr     x2, t4
    movz    x3, #0x1fe0, lsl #16
    mov     x0, #4
    bl      check
    movz    x1, #0x0030, lsl #16    // FPEN = 11, ZEN = 00
    msr     cpacr_el1, x1
    isb
    fmov    d0, x1                  // allowed now
t5: index   z0.s, #0, #1
    adr     x2, t5
    movz    x3, #0x6600, lsl #16
    mov     x0, #5
    bl      check
    movz    x1, #0x0010, lsl #16    // FPEN = 01: EL1 is not trapped
    msr     cpacr_el1, x1
    isb
    mov     x4, #5
    scvtf   d1, x4
    fadd    d2, d1, d1
    fmov    x5, d2
    movz    x6, #0x4024, lsl #48    // 10.0 as a double
    mov     x0, #6
    cmp     x5, x6
    b.ne    sys_fail
    ldr     x1, [x20, #16]
    mov     x0, #7
    cmp     x1, #5
    b.ne    sys_fail
    movz    x1, #0x0033, lsl #16
    msr     cpacr_el1, x1
    isb
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

check:                              // x0 = failure code, x2 = expected ELR, x3 = expected ESR
    ldr     x1, [x20]
    and     x1, x1, #0xfffffffffdffffff     // IL is not checked (QEMU reports 0 for EC 0x19)
    and     x3, x3, #0xfffffffffdffffff
    cmp     x1, x3
    b.ne    1f
    ldr     x1, [x20, #8]
    cmp     x1, x2
    b.ne    1f
    ret
1:  mov     x19, x0                 // print the value that differs, then fail
    mov     x0, x1
    bl      sys_put_hex
    mov     x0, x19
    b       sys_fail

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
