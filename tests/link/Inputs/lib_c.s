    .text
    .globl  fn_c
fn_c:
    stp     x29, x30, [sp, #-16]!
    adrp    x0, msg_c
    add     x0, x0, :lo12:msg_c
    bl      print
    ldp     x29, x30, [sp], #16
    ret
    .section .rodata, "a"
msg_c:
    .asciz  "fn_c (pulled in by fn_b)\n"
