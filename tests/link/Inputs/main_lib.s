    .text
    .globl  _start
_start:
    bl      fn_a
    bl      fn_b
    mov     x0, #0
    bl      exit
