#include "kernel.h"

#define UART0_BASE 0x09000000UL
#define UART_DR    (*(volatile uint32_t *)(UART0_BASE + 0x00))
#define UART_FR    (*(volatile uint32_t *)(UART0_BASE + 0x18))
#define UART_CR    (*(volatile uint32_t *)(UART0_BASE + 0x30))
#define UART_IMSC  (*(volatile uint32_t *)(UART0_BASE + 0x38))

#define UART_FR_RXFE (1U << 4)
#define UART_FR_TXFF (1U << 5)

void uart_init(void) {
    UART_CR = 0;
    UART_IMSC = 0;
    UART_CR = (1U << 0) | (1U << 8) | (1U << 9); /* UARTEN | TXE | RXE */
}

void uart_putc(char c) {
    while (UART_FR & UART_FR_TXFF) {
    }
    UART_DR = (uint32_t)(unsigned char)c;
}

int uart_getc_nonblock(void) {
    if (UART_FR & UART_FR_RXFE) {
        return -1;
    }
    return (int)(UART_DR & 0xFFU);
}

void uart_puts(const char *s) {
    while (*s) {
        if (*s == '\n') {
            uart_putc('\r');
        }
        uart_putc(*s++);
    }
}
