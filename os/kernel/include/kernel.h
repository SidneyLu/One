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

#define KERNEL_VA_BASE 0xFFFF000000000000UL

/* Virtual memory (vm.c) */
void     vm_init(void);
uint64_t vm_kernel_pgtbl(void);
int      vm_map_page(uint64_t *l0, uint64_t va, uint64_t pa, uint64_t flags);
void     vm_switch_ttbr0(uint64_t pa);
void     vm_tlbi_all(void);

/* Processes & scheduler (proc.c) */
void proc_init(void);
void proc_start_init(void);
int  proc_current_pid(void);
void proc_exit(int code);

/* virtio-blk & filesystem (virtio_blk.c, fs.c) */
int      virtio_blk_init(void);
int      virtio_blk_read(uint64_t sector, void *buf);
int      virtio_blk_write(uint64_t sector, const void *buf);
int      fs_init(void);
int      fs_is_mounted(void);
uint32_t fs_total_blocks(void);
int      fs_write_file(const char *name, const char *data, size_t len);
int      fs_read_file(const char *name, char *out, size_t cap);
int      fs_delete_file(const char *name);
int      fs_list_dir(char *out, size_t cap);

/* FP/SIMD/SVE lazy switching (fpu.c) */
void     fpu_init(void);
uint64_t fpu_max_vl_bits(void);

/* GPU & input drivers (gpu_input.c) */
int  gpu_input_init(void);
int  gpu_desktop_ready(void);
void gpu_desktop_loop(void);

/* Entry */
void kmain(void);

#endif
