// PSCI through HVC #0: PSCI_VERSION answers, MIGRATE (not supported on One-virt) returns
// NOT_SUPPORTED (-1), and SYSTEM_OFF ends the run with exit code 0 (the test prints PASS itself,
// then powers off).
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    movz    x0, #0x8400, lsl #16    // PSCI_VERSION
    hvc     #0
    mov     x0, x0
    movn    w1, #0
    cmp     w0, w1
    mov     x0, #1
    b.eq    sys_fail
    movz    x0, #0x0005
    movk    x0, #0x8400, lsl #16    // MIGRATE
    hvc     #0
    movn    w1, #0
    cmp     w0, w1
    mov     x0, #2
    b.ne    sys_fail
    adr     x0, pass_text
    bl      sys_puts
    movz    x0, #0x0008
    movk    x0, #0x8400, lsl #16    // SYSTEM_OFF
    hvc     #0
    mov     x0, #3                  // SYSTEM_OFF returned
    b       sys_fail

    .section .rodata
pass_text:
    .asciz  "PASS\n"
