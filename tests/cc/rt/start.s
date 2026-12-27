// _start for freestanding Linux test programs: main(argc, argv, envp), then exit.
    .text
    .globl  _start
_start:
    mov     x29, #0
    mov     x30, #0
    mov     x9, sp
    adrp    x10, rt_initial_sp
    str     x9, [x10, :lo12:rt_initial_sp]
    ldr     x0, [x9]                // argc
    add     x1, x9, #8              // argv
    add     x2, x1, x0, lsl #3
    add     x2, x2, #8              // envp
    bl      main
    mov     x19, x0
    bl      rt_flush
    mov     x0, x19
    mov     x8, #94                 // exit_group
    svc     #0

    .globl  rt_syscall
rt_syscall:                         // rt_syscall(n, a, b, c, d, e, f)
    mov     x8, x0
    mov     x0, x1
    mov     x1, x2
    mov     x2, x3
    mov     x3, x4
    mov     x4, x5
    mov     x5, x6
    svc     #0
    ret

    .bss
    .balign 8
    .globl  rt_initial_sp
rt_initial_sp:
    .zero   8
