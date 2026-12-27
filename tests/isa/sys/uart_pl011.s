// PL011 UART0: FR (TXFF clear, RXFE set without input), DR writes reach the console,
// CR/LCR_H/IBRD/FBRD accept writes, IMSC reads back, RIS shows no receive interrupt.
// ONETEST-OUTPUT: UART: Hello, One-virt!
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    movz    x19, #0x0900, lsl #16
    mov     w1, #13
    str     w1, [x19, #0x24]        // IBRD
    mov     w1, #1
    str     w1, [x19, #0x28]        // FBRD
    mov     w1, #0x70
    str     w1, [x19, #0x2c]        // LCR_H: 8 bits, FIFOs
    mov     w1, #0x301
    str     w1, [x19, #0x30]        // CR: UARTEN | TXE | RXE
    ldr     w1, [x19, #0x18]        // FR
    mov     x0, #1
    tbnz    w1, #5, sys_fail        // TXFF
    mov     x0, #2
    tbz     w1, #4, sys_fail        // RXFE
    adr     x20, message
1:  ldrb    w2, [x20], #1
    cbz     w2, 3f
2:  ldr     w1, [x19, #0x18]
    tbnz    w1, #5, 2b
    str     w2, [x19]               // DR
    b       1b
3:  mov     w1, #0x10               // IMSC.RXIM
    str     w1, [x19, #0x38]
    ldr     w3, [x19, #0x38]
    mov     x0, #3
    cmp     w3, #0x10
    b.ne    sys_fail
    str     wzr, [x19, #0x38]
    mov     w1, #0x7ff
    str     w1, [x19, #0x44]        // ICR
    ldr     w3, [x19, #0x3c]        // RIS: no receive interrupt
    mov     x0, #4
    tbnz    w3, #4, sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

    .section .rodata
message:
    .asciz  "UART: Hello, One-virt!\n"
