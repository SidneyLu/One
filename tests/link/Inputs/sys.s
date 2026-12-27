// Tiny runtime for the link tests: print(str), exit(code).
    .text
    .globl  print
print:                              // x0 = NUL-terminated string
    mov     x1, x0
    mov     x2, #0
1:  ldrb    w3, [x1, x2]
    cbz     w3, 2f
    add     x2, x2, #1
    b       1b
2:  mov     x0, #1
    mov     x8, #64                 // write
    svc     #0
    ret

    .globl  exit
exit:
    mov     x8, #93
    svc     #0
