    .text
    .globl  fn_a
fn_a:
    stp     x29, x30, [sp, #-16]!
    adrp    x0, msg_a
    add     x0, x0, :lo12:msg_a
    bl      print
    ldp     x29, x30, [sp], #16
    ret
    .section .rodata, "a"
msg_a:
    .asciz  "fn_a\n"
