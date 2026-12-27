    .text
    .globl  greet
greet:
    stp     x29, x30, [sp, #-16]!
    adrp    x0, msg
    add     x0, x0, :lo12:msg
    bl      print
    ldp     x29, x30, [sp], #16
    ret

    .section .rodata, "a"
msg:
    .asciz  "hello from greet.o\n"

    .data
    .globl  exit_code
    .balign 4
exit_code:
    .word   3
