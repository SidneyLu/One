// Start-up code for sys/fp/neon/sve2 tests: a vector table that reports unexpected
// exceptions, FP/SIMD/SVE enabled through CPACR_EL1, and the SVE vector length taken from
// __sve_vq (in units of 128 bits; tests override the weak default of 2, i.e. VL = 256).
    .section .text.start, "ax"
    .globl  _start
_start:
    adr     x0, __stack_top
    mov     sp, x0
    adr     x0, crt_vectors
    msr     vbar_el1, x0
    movz    x0, #0x33, lsl #16      // CPACR_EL1.FPEN = ZEN = 0b11
    msr     cpacr_el1, x0
    isb
    mrs     x0, id_aa64pfr0_el1
    ubfx    x0, x0, #32, #4         // SVE field
    cbz     x0, 1f
    adr     x1, __sve_vq
    ldr     x1, [x1]
    sub     x1, x1, #1
    msr     zcr_el1, x1
    isb
1:  bl      test_main
    mov     x2, x0
    cbnz    x2, crt_exit
    adr     x1, pass_msg
    mov     x0, #4                  // SYS_WRITE0
    hlt     #0xf000
    .globl  crt_exit
crt_exit:                           // x2 = exit code
    sub     sp, sp, #16
    movz    x3, #0x0026
    movk    x3, #0x2, lsl #16
    stp     x3, x2, [sp]
    mov     x1, sp
    mov     x0, #0x18               // SYS_EXIT
    hlt     #0xf000
2:  b       2b

crt_unexpected:                     // x9 = vector index
    adr     x1, unexpected_msg
    mov     x0, #4
    hlt     #0xf000
    mov     x2, #254
    b       crt_exit

    .balign 2048
crt_vectors:                        // 16 entries of 128 bytes; x9 = entry index
    mov     x9, #0
    b       crt_unexpected
    .balign 128
    mov     x9, #1
    b       crt_unexpected
    .balign 128
    mov     x9, #2
    b       crt_unexpected
    .balign 128
    mov     x9, #3
    b       crt_unexpected
    .balign 128
    mov     x9, #4
    b       crt_unexpected
    .balign 128
    mov     x9, #5
    b       crt_unexpected
    .balign 128
    mov     x9, #6
    b       crt_unexpected
    .balign 128
    mov     x9, #7
    b       crt_unexpected
    .balign 128
    mov     x9, #8
    b       crt_unexpected
    .balign 128
    mov     x9, #9
    b       crt_unexpected
    .balign 128
    mov     x9, #10
    b       crt_unexpected
    .balign 128
    mov     x9, #11
    b       crt_unexpected
    .balign 128
    mov     x9, #12
    b       crt_unexpected
    .balign 128
    mov     x9, #13
    b       crt_unexpected
    .balign 128
    mov     x9, #14
    b       crt_unexpected
    .balign 128
    mov     x9, #15
    b       crt_unexpected

    .section .rodata.crt, "a"
pass_msg:
    .asciz  "PASS\n"
unexpected_msg:
    .asciz  "FAIL unexpected exception\n"
    .balign 8
    .weak   __sve_vq
__sve_vq:
    .quad   2
