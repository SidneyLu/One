// Uses every relocation type from docs/spec/abi.md §4 against symbols defined in relocs_defs.s
// and checks the results at run time. Exit code = number of the first failing check.
    .text
    .globl  _start
_start:
    adrp    x19, table                  // reference address of `table`
    add     x19, x19, :lo12:table

    mov     x20, #1                     // 1: ABS64 in data
    adrp    x0, ptrs
    ldr     x1, [x0, :lo12:ptrs]
    cmp     x1, x19
    b.ne    fail

    mov     x20, #2                     // 2: ABS64 with addend
    ldr     x1, [x0, :lo12:ptrs + 8]
    add     x2, x19, #16
    cmp     x1, x2
    b.ne    fail

    mov     x20, #3                     // 3: PREL32: target - place
    adrp    x3, prel32
    add     x3, x3, :lo12:prel32
    ldrsw   x4, [x3]
    add     x4, x4, x3
    cmp     x4, x19
    b.ne    fail

    mov     x20, #4                     // 4: PREL64
    adrp    x3, prel64
    add     x3, x3, :lo12:prel64
    ldr     x4, [x3]
    add     x4, x4, x3
    cmp     x4, x19
    b.ne    fail

    mov     x20, #5                     // 5: ABS32 (the image is below 4 GiB)
    adrp    x3, abs32
    ldr     w4, [x3, :lo12:abs32]
    cmp     x4, x19
    b.ne    fail

    mov     x20, #6                     // 6: MOVW_UABS_G0..G3
    movz    x5, #:abs_g3:table
    movk    x5, #:abs_g2_nc:table
    movk    x5, #:abs_g1_nc:table
    movk    x5, #:abs_g0_nc:table
    cmp     x5, x19
    b.ne    fail

    mov     x20, #7                     // 7: LDST8/16/32/64/128_ABS_LO12_NC
    adrp    x6, table
    ldrb    w7, [x6, :lo12:table]
    cmp     w7, #0x11
    b.ne    fail
    ldrh    w7, [x6, :lo12:table + 2]
    mov     w8, #0x4433
    cmp     w7, w8
    b.ne    fail
    ldr     w7, [x6, :lo12:table + 4]
    ldr     x9, [x6, :lo12:table + 8]
    adrp    x10, qtable
    ldr     q0, [x10, :lo12:qtable]
    fmov    x11, d0
    cmp     x11, x9
    b.ne    fail

    mov     x20, #8                     // 8: ADR_PREL_LO21 and LD_PREL_LO19
    adr     x12, nearby
    ldr     x13, nearby
    ldr     x14, [x12]
    cmp     x13, x14
    b.ne    fail

    mov     x20, #9                     // 9: CALL26/JUMP26/CONDBR19/TSTBR14 to another object
    mov     x0, #0
    bl      add_one
    cmp     x0, #1
    b.ne    fail
    cbz     x0, fail
    tbz     x0, #0, fail
    cmp     x0, #1
    b.eq    far_label
    b       fail
    .globl  back_from_far
back_from_far:

    adrp    x0, ok_msg
    add     x0, x0, :lo12:ok_msg
    bl      print
    mov     x0, #0
    bl      exit
fail:
    mov     x0, x20
    bl      exit

nearby:
    .quad   0x0123456789abcdef

    .section .rodata, "a"
ok_msg:
    .asciz  "relocs ok\n"
