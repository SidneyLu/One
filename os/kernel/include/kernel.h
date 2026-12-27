#ifndef ONEOS_KERNEL_H
#define ONEOS_KERNEL_H

#include <stddef.h>
#include <stdint.h>

/* PL011 UART0 */
void uart_init(void);
void uart_putc(char c);
int  uart_getc_nonblock(void);
void uart_puts(const char *s);

/* Formatted output and panic */
void kprintf(const char *fmt, ...);
void panic(const char *msg);

/* Power */
void psci_system_off(void);

/* Entry */
void kmain(void);

#endif
