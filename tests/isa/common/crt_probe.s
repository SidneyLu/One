// Start-up code for the "probe" variant of generated tests (used only by tools/gen/gen_isa.py,
// only on QEMU): runs test_main, then prints every 64-bit result slot as 16 hex digits.
// Expects the test to export `results` and `results_count`.
    .section .text.start, "ax"
    .globl  _start
_start:
    adr     x0, __stack_top
    mov     sp, x0
    movz    x0, #0x33, lsl #16      // enable FP/SIMD/SVE
    msr     cpacr_el1, x0
    isb
    mrs     x0, id_aa64pfr0_el1
    ubfx    x0, x0, #32, #4
    cbz     x0, 1f
    adr     x1, __sve_vq
    ldr     x1, [x1]
    sub     x1, x1, #1
    msr     zcr_el1, x1
    isb
1:  bl      test_main
    adr     x19, results
    adr     x20, results_count
    ldr     x20, [x20]
2:  cbz     x20, 3f
    ldr     x0, [x19], #8
    bl      print_hex64
    sub     x20, x20, #1
    b       2b
3:  sub     sp, sp, #16
    movz    x3, #0x0026
    movk    x3, #0x2, lsl #16
    stp     x3, xzr, [sp]
    mov     x1, sp
    mov     x0, #0x18
    hlt     #0xf000
4:  b       4b

print_hex64:                        // x0 = value; prints "%016x\n"
    sub     sp, sp, #32
    mov     x2, #60
    mov     x3, sp
5:  lsr     x4, x0, x2
    and     x4, x4, #0xf
    cmp     x4, #10
    add     x5, x4, #'0'
    add     x6, x4, #('a' - 10)
    csel    x5, x5, x6, lo
    strb    w5, [x3], #1
    subs    x2, x2, #4
    b.ge    5b
    mov     w5, #'\n'
    strb    w5, [x3], #1
    strb    wzr, [x3]
    mov     x1, sp
    mov     x0, #4
    hlt     #0xf000
    add     sp, sp, #32
    ret

    .section .rodata.crt, "a"
    .balign 8
    .weak   __sve_vq
__sve_vq:
    .quad   2
