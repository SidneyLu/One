// A strong definition overrides a weak one; an undefined weak symbol resolves to 0.
    .text
    .globl  _start
_start:
    adrp    x0, config_value
    ldr     w1, [x0, :lo12:config_value]
    cmp     w1, #7
    b.ne    bad
    adrp    x2, weak_ptr
    ldr     x3, [x2, :lo12:weak_ptr]
    cbnz    x3, bad
    bl      hook                        // weak function, defined once
    cmp     x0, #42
    b.ne    bad
    adrp    x0, ok
    add     x0, x0, :lo12:ok
    bl      print
    mov     x0, #0
    bl      exit
bad:
    mov     x0, #1
    bl      exit

    .weak   optional_fn
    .data
    .balign 8
weak_ptr:
    .quad   optional_fn
    .section .rodata, "a"
ok:
    .asciz  "weak ok\n"
