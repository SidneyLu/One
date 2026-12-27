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

/* Trap frame saved by vectors.S */
typedef struct {
    uint64_t x[31];
    uint64_t elr;
    uint64_t spsr;
    uint64_t sp_el0;
} trapframe_t;

/* Exceptions, GICv2, timer */
void trap_init(void);
void gic_init(void);
void gic_enable_irq(uint32_t intid);
void timer_init(void);
uint64_t timer_get_ticks(void);
void irq_enable(void);
void irq_disable(void);
void cpu_wfi(void);

/* Physical memory allocator (pmm.c) */
void     pmm_init(void);
void    *pmm_alloc(void);
void     pmm_free(void *page);
uint64_t pmm_free_count(void);

/* Entry */
void kmain(void);

#endif
