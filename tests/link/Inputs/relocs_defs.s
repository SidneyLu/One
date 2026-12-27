    .text
    .globl  add_one
add_one:
    add     x0, x0, #1
    ret

    .globl  far_label
far_label:
    b       back_from_far

    .data
    .globl  table, ptrs, prel32, prel64, abs32, qtable
    .balign 16
table:
    .byte   0x11, 0x22, 0x33, 0x44
    .word   0x55667788
    .quad   0x99aabbccddeeff00
    .quad   0
    .balign 16                          // LDST128_ABS_LO12_NC requires a 16-byte aligned target
qtable:
    .quad   0x99aabbccddeeff00, 0
ptrs:
    .quad   table
    .quad   table + 16
prel32:
    .word   table - .
    .balign 8
prel64:
    .quad   table - .
abs32:
    .word   table
