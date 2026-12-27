    .text
    .globl  _start
_start:
    bl      greet
    adrp    x0, exit_code
    ldr     w0, [x0, :lo12:exit_code]
    bl      exit
