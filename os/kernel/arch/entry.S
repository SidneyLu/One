    .section .text.boot, "ax"
    .globl _start
_start:
    /* Only CPU 0 proceeds; others park. */
    mrs     x1, mpidr_el1
    and     x1, x1, #0xff
    cbz     x1, 1f
0:  wfi
    b       0b

1:
    /* Set up EL1 stack. */
    adrp    x0, __stack_top
    add     x0, x0, :lo12:__stack_top
    mov     sp, x0

    /* Zero BSS (excluding stack). */
    adrp    x1, __bss_start
    add     x1, x1, :lo12:__bss_start
    adrp    x2, __bss_end
    add     x2, x2, :lo12:__bss_end
2:  cmp     x1, x2
    b.hs    3f
    str     xzr, [x1], #8
    b       2b

3:
    mov     x29, #0
    mov     x30, #0
    bl      kmain

4:  wfi
    b       4b

    .text
    .globl psci_system_off
psci_system_off:
    movz    x0, #0x0008
    movk    x0, #0x8400, lsl #16
    hvc     #0
5:  wfi
    b       5b
