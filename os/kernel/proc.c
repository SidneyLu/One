#include "kernel.h"

#define MAX_PROCS 16
#define PTE_AP_EL0_RW (1UL << 6)
#define USER_CODE_VA  0x0000000080000000UL
#define USER_STACK_VA 0x0000000080400000UL

typedef enum {
    PROC_UNUSED = 0,
    PROC_RUNNABLE,
    PROC_RUNNING,
    PROC_ZOMBIE
} proc_state_t;

typedef struct {
    int pid;
    proc_state_t state;
    uint64_t *pgtbl;
    uint64_t kstack_top;
    uint64_t sp;
    int exit_code;
} proc_t;

static proc_t procs[MAX_PROCS];
static int current_pid = -1;

extern void enter_user(uint64_t entry, uint64_t user_sp);

/* Minimal AArch64 EL0 init payload:
 *   mov x0, #1
 *   adr x1, msg
 *   mov x2, #28
 *   mov x8, #64   (SYS_write)
 *   svc #0
 *   mov x0, #0
 *   mov x8, #94   (SYS_exit_group)
 *   svc #0
 * msg: "init: hello from user space\n"
 */
static const uint8_t init_code[] = {
    0x20, 0x00, 0x80, 0xd2, /* mov x0, #1 */
    0xe1, 0x00, 0x00, 0x10, /* adr x1, +0x1c */
    0x82, 0x03, 0x80, 0xd2, /* mov x2, #28 */
    0x08, 0x08, 0x80, 0xd2, /* mov x8, #64 (write) */
    0x01, 0x00, 0x00, 0xd4, /* svc #0 */
    0x00, 0x00, 0x80, 0xd2, /* mov x0, #0 */
    0xc8, 0x0b, 0x80, 0xd2, /* mov x8, #94 (exit_group) */
    0x01, 0x00, 0x00, 0xd4, /* svc #0 */
    'i','n','i','t',':',' ','h','e','l','l','o',' ','f','r','o','m',' ',
    'u','s','e','r',' ','s','p','a','c','e','\n'
};

static uint64_t *user_pgtbl_create(void) {
    uint64_t *l0 = (uint64_t *)pmm_alloc();
    uint64_t *k0 = (uint64_t *)(uintptr_t)vm_kernel_pgtbl();
    if (!l0) panic("user_pgtbl_create: oom");
    /* Share kernel L0[0] for identity MMIO/RAM while in EL1 */
    l0[0] = k0[0];
    return l0;
}

void proc_init(void) {
    for (int i = 0; i < MAX_PROCS; i++) {
        procs[i].state = PROC_UNUSED;
        procs[i].pid = i;
    }
}

void proc_start_init(void) {
    proc_t *p = &procs[1];
    p->pid = 1;
    p->state = PROC_RUNNING;
    p->pgtbl = user_pgtbl_create();

    uint8_t *code_page = (uint8_t *)pmm_alloc();
    uint8_t *stack_page = (uint8_t *)pmm_alloc();
    if (!code_page || !stack_page) panic("proc_start_init: oom");

    for (size_t i = 0; i < sizeof(init_code); i++) {
        code_page[i] = init_code[i];
    }

    if (vm_map_page(p->pgtbl, USER_CODE_VA, (uint64_t)(uintptr_t)code_page, PTE_AP_EL0_RW) != 0 ||
        vm_map_page(p->pgtbl, USER_STACK_VA, (uint64_t)(uintptr_t)stack_page, PTE_AP_EL0_RW) != 0) {
        panic("proc_start_init: vm_map_page failed");
    }

    current_pid = 1;
    vm_switch_ttbr0((uint64_t)(uintptr_t)p->pgtbl);
    kprintf("[proc] init started\n");
    enter_user(USER_CODE_VA, USER_STACK_VA + 4096UL);
}

int proc_current_pid(void) {
    return current_pid;
}

void proc_exit(int code) {
    if (current_pid >= 0 && current_pid < MAX_PROCS) {
        procs[current_pid].state = PROC_ZOMBIE;
        procs[current_pid].exit_code = code;
    }
    if (gpu_desktop_ready()) {
        kprintf("[gui] desktop running (close window to exit)\n");
        for (;;) {
            cpu_wfi();
        }
    }
    psci_system_off();
}
