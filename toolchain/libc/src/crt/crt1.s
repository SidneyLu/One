    .text
    .globl _start
_start:
    mov     x29, #0
    mov     x30, #0
    ldr     x0, [sp]                // argc
    add     x1, sp, #8              // argv
    add     x2, x1, x0, lsl #3
    add     x2, x2, #8              // envp
    adrp    x9, environ
    str     x2, [x9, :lo12:environ]
    bl      main
    bl      exit
1:  b       1b
