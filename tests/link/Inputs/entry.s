// Entered through -e my_entry; checks that it was linked above the requested image base.
    .text
    .globl  _start
_start:
    mov     x0, #9
    bl      exit
    .globl  my_entry
my_entry:
    adr     x1, my_entry
    mov     x2, #0x500000
    cmp     x1, x2
    b.lo    1f
    adrp    x0, msg
    add     x0, x0, :lo12:msg
    bl      print
    mov     x0, #0
    bl      exit
1:  mov     x0, #2
    bl      exit
    .section .rodata, "a"
msg:
    .asciz  "entered via my_entry above 0x500000\n"
