#include "kernel.h"

void kmain(void) {
    uart_init();
    kprintf("OneOS booting\n");
    trap_init();
    gic_init();
    timer_init();
    pmm_init();
    vm_init();
    fpu_init();
    (void)fs_init();
    (void)gpu_input_init();
    proc_init();
    irq_enable();
    while (timer_get_ticks() < 3) {
        cpu_wfi();
    }
    proc_start_init();
    psci_system_off();
}
