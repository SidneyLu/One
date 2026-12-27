#include "kernel.h"

#define GICD_BASE 0x08000000UL
#define GICC_BASE 0x08010000UL

#define GICD_CTLR       (*(volatile uint32_t *)(GICD_BASE + 0x000))
#define GICD_ISENABLER0 (*(volatile uint32_t *)(GICD_BASE + 0x100))
#define GICD_ISENABLER1 (*(volatile uint32_t *)(GICD_BASE + 0x104))
#define GICD_IPRIORITYR(n) (*(volatile uint8_t *)(GICD_BASE + 0x400 + (n)))

#define GICC_CTLR (*(volatile uint32_t *)(GICC_BASE + 0x000))
#define GICC_PMR  (*(volatile uint32_t *)(GICC_BASE + 0x004))
#define GICC_IAR  (*(volatile uint32_t *)(GICC_BASE + 0x00C))
#define GICC_EOIR (*(volatile uint32_t *)(GICC_BASE + 0x010))

extern void trap_set_vbar(void *addr);
extern char vectors[];
extern uint64_t timer_read_cntfrq(void);
extern void timer_write_tval(uint64_t v);
extern void timer_write_ctl(uint64_t v);
extern uint64_t sys_read_esr(void);
extern uint64_t sys_read_far(void);

static volatile uint64_t timer_ticks = 0;
static uint64_t timer_interval = 0;

void gic_init(void) {
    GICD_CTLR = 0;
    GICC_CTLR = 0;
    GICC_PMR = 0xFFU;
    GICD_IPRIORITYR(30) = 0x80U;
    GICD_ISENABLER0 = (1U << 30); /* PPI 30: EL1 physical timer */
    GICD_CTLR = 1U;
    GICC_CTLR = 1U;
}

void gic_enable_irq(uint32_t intid) {
    if (intid < 32) {
        GICD_IPRIORITYR(intid) = 0x80U;
        GICD_ISENABLER0 = (1U << intid);
    } else if (intid < 64) {
        GICD_IPRIORITYR(intid) = 0x80U;
        GICD_ISENABLER1 = (1U << (intid - 32));
    }
}

void timer_init(void) {
    uint64_t freq = timer_read_cntfrq();
    if (freq == 0) freq = 62500000UL;
    timer_interval = freq / 100UL; /* 100 Hz */
    if (timer_interval == 0) timer_interval = 1000UL;
    timer_write_tval(timer_interval);
    timer_write_ctl(1UL); /* ENABLE */
}

uint64_t timer_get_ticks(void) {
    return timer_ticks;
}

void trap_init(void) {
    trap_set_vbar(vectors);
}

void trap_sync(trapframe_t *tf) {
    uint64_t esr = sys_read_esr();
    uint64_t far = sys_read_far();
    uint32_t ec = (uint32_t)((esr >> 26) & 0x3FU);
    if (ec == 0x15U) { /* SVC from AArch64 EL0 */
        uint64_t num = tf->x[8];
        if (num == 64UL) { /* SYS_write */
            uint64_t fd = tf->x[0];
            const char *buf = (const char *)(uintptr_t)tf->x[1];
            uint64_t len = tf->x[2];
            if (fd == 1UL || fd == 2UL) {
                for (uint64_t i = 0; i < len; i++) {
                    if (buf[i] == '\n') uart_putc('\r');
                    uart_putc(buf[i]);
                }
                tf->x[0] = len;
            } else {
                tf->x[0] = (uint64_t)(-9); /* EBADF */
            }
            return;
        }
        if (num == 93UL || num == 94UL) { /* SYS_exit / SYS_exit_group */
            proc_exit((int)tf->x[0]);
            return;
        }
        if (num == 172UL) { /* SYS_getpid */
            tf->x[0] = (uint64_t)proc_current_pid();
            return;
        }
        tf->x[0] = (uint64_t)(-38); /* ENOSYS */
        return;
    }
    kprintf("sync trap: ec=0x%x esr=0x%llx far=0x%llx elr=0x%llx\n",
            ec, (unsigned long long)esr, (unsigned long long)far, (unsigned long long)tf->elr);
    panic("unhandled synchronous exception");
}

void trap_irq(trapframe_t *tf) {
    (void)tf;
    uint32_t iar = GICC_IAR;
    uint32_t intid = iar & 0x3FFU;
    if (intid == 30U) {
        timer_ticks++;
        timer_write_tval(timer_interval);
        if (timer_ticks == 3) {
            kprintf("[irq] timer ok\n");
        }
    }
    if (intid < 1020U) {
        GICC_EOIR = iar;
    }
}

void trap_unexpected(trapframe_t *tf) {
    kprintf("unexpected trap elr=0x%llx\n", (unsigned long long)tf->elr);
    panic("unexpected exception");
}
