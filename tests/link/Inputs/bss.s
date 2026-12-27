// .bss must be zero, .data initialised, .rodata readable; a 1 MiB .bss spans several pages.
    .text
    .globl  _start
_start:
    adrp    x0, big
    add     x0, x0, :lo12:big
    mov     x1, #(1 << 20)
1:  ldrb    w2, [x0], #1
    cbnz    w2, bad
    subs    x1, x1, #1
    b.ne    1b
    adrp    x3, initialised
    ldr     x4, [x3, :lo12:initialised]
    movz    x5, #0xcafe
    cmp     x4, x5
    b.ne    bad
    adrp    x0, msg
    add     x0, x0, :lo12:msg
    bl      print
    mov     x0, #0
    bl      exit
bad:
    mov     x0, #1
    bl      exit

    .data
    .balign 8
initialised:
    .quad   0xcafe
    .bss
    .balign 4096
big:
    .zero   (1 << 20)
    .section .rodata, "a"
msg:
    .asciz  "bss and data ok\n"
