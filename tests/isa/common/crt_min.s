// Start-up code for mini/int tests. Uses only `mini` instructions (docs/spec/isa-subset.md §1).
// test_main returns 0 when every check passed, otherwise the exit code of the failing case
// (it has already printed "FAIL <case>").
    .section .text.start, "ax"
    .globl  _start
_start:
    adr     x0, __stack_top
    add     sp, x0, #0
    bl      test_main
    add     x2, x0, #0
    cbnz    x2, 1f
    adr     x1, pass_msg
    movz    x0, #4                  // SYS_WRITE0
    hlt     #0xf000
1:  sub     sp, sp, #16             // SYS_EXIT parameter block {0x20026, code} on the stack
    movz    x3, #0x0026
    movk    x3, #0x2, lsl #16
    str     x3, [sp, #0]
    str     x2, [sp, #8]
    add     x1, sp, #0
    movz    x0, #0x18               // SYS_EXIT
    hlt     #0xf000
2:  b       2b

    .section .rodata.crt, "a"
pass_msg:
    .asciz  "PASS\n"
