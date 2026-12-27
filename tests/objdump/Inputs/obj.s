// Input for the objdump/readelf tests: several sections, symbols of every kind, relocations.
    .text
    .globl  _start
    .type   _start, @function
_start:
    adrp    x0, message
    add     x0, x0, :lo12:message
    bl      helper
    bl      external_fn
    mov     x8, #93
    svc     #0
    .size   _start, . - _start

    .type   helper, @function
helper:
    ldr     x1, counter
    add     x1, x1, #1
    ret
    .size   helper, . - helper

    .weak   weak_fn
weak_fn:
    ret

    .data
    .globl  counter
    .balign 8
counter:
    .quad   41
    .quad   message

    .section .rodata, "a"
message:
    .asciz  "hello, objdump\n"

    .bss
    .balign 16
buffer:
    .zero   256
