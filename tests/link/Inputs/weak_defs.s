    .data
    .weak   config_value
    .balign 4
config_value:
    .word   1

    .text
    .weak   hook
hook:
    mov     x0, #42
    ret
