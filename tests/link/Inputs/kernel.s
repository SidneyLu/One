    .section .text.boot, "ax"
    .globl  _start
_start:
    adrp    x0, __bss_start
    adrp    x1, __bss_end
    b       kmain

    .text
    .globl  kmain
kmain:
    adrp    x2, banner
    adrp    x3, _end
    b       .

    .section .rodata, "a"
banner:
    .asciz  "OneOS booting"

    .data
    .balign 8
counter:
    .quad   1

    .bss
    .balign 16
stack:
    .zero   16384
