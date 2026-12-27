#include "kernel.h"

void kmain(void) {
    uart_init();
    kprintf("OneOS booting\n");
    psci_system_off();
}
