#include "kernel.h"

/* VMSAv8-64 4KB granule, 48-bit VA (T0SZ=T1SZ=16).
 * Entry 0..1G: Device MMIO (GIC, UART, virtio) via 1GB block descriptor.
 * Entry 1G..2G: Normal RAM (0x4000_0000..0x7FFF_FFFF) via 1GB block descriptor.
 * Both TTBR0 (identity) and TTBR1 (direct map) map these cleanly.
 */
#define PTE_VALID   (1UL << 0)
#define PTE_TABLE   (1UL << 1)
#define PTE_AF      (1UL << 10)
#define PTE_SH_ISH  (3UL << 8)
#define PTE_ATTR_DEV (0UL << 2) /* MAIR idx 0 = 0x00 Device-nGnRnE */
#define PTE_ATTR_MEM (1UL << 2) /* MAIR idx 1 = 0xFF Normal WB */

#define MAIR_VAL 0x000000000000FF00UL
/* T0SZ=16, T1SZ=16, TG0=0 (4KB), TG1=2 (4KB), IPS=2 (40-bit PA) */
#define TCR_VAL  ((16UL << 0) | (16UL << 16) | (2UL << 30) | (2UL << 32) | (3UL << 12) | (3UL << 28))

extern void vm_enable_mmu(uint64_t ttbr0, uint64_t ttbr1, uint64_t mair, uint64_t tcr);

static uint64_t *kernel_l0 = NULL;
static uint64_t *kernel_l1 = NULL;

void vm_init(void) {
    kernel_l0 = (uint64_t *)pmm_alloc();
    kernel_l1 = (uint64_t *)pmm_alloc();
    if (!kernel_l0 || !kernel_l1) {
        panic("vm_init: out of memory");
    }

    kernel_l0[0] = ((uint64_t)(uintptr_t)kernel_l1) | PTE_TABLE | PTE_VALID;
    /* 0x0000_0000..0x3FFF_FFFF: Device MMIO (1GB block) */
    kernel_l1[0] = 0x00000000UL | PTE_VALID | PTE_AF | PTE_ATTR_DEV;
    /* 0x4000_0000..0x7FFF_FFFF: Normal RAM (1GB block) */
    kernel_l1[1] = 0x40000000UL | PTE_VALID | PTE_AF | PTE_SH_ISH | PTE_ATTR_MEM;

    uint64_t pt = (uint64_t)(uintptr_t)kernel_l0;
    vm_enable_mmu(pt, pt, MAIR_VAL, TCR_VAL);

    /* Verify direct map access in high half works */
    volatile uint32_t *hi_uart_fr = (volatile uint32_t *)(KERNEL_VA_BASE + 0x09000018UL);
    (void)*hi_uart_fr;

    kprintf("[vm] paging on\n");
}

uint64_t vm_kernel_pgtbl(void) {
    return (uint64_t)(uintptr_t)kernel_l0;
}

int vm_map_page(uint64_t *l0, uint64_t va, uint64_t pa, uint64_t flags) {
    uint64_t i0 = (va >> 39) & 0x1FFUL;
    uint64_t i1 = (va >> 30) & 0x1FFUL;
    uint64_t i2 = (va >> 21) & 0x1FFUL;
    uint64_t i3 = (va >> 12) & 0x1FFUL;

    uint64_t *t[3];
    t[0] = l0;
    uint64_t idxs[3] = { i0, i1, i2 };
    for (int lvl = 0; lvl < 3; lvl++) {
        uint64_t ent = t[lvl][idxs[lvl]];
        if (!(ent & PTE_VALID)) {
            uint64_t *np = (uint64_t *)pmm_alloc();
            if (!np) return -1;
            ent = ((uint64_t)(uintptr_t)np) | PTE_TABLE | PTE_VALID;
            t[lvl][idxs[lvl]] = ent;
        }
        if (lvl < 2) {
            t[lvl + 1] = (uint64_t *)(uintptr_t)(ent & 0x0000FFFFFFFFF000UL);
        } else {
            uint64_t *l3 = (uint64_t *)(uintptr_t)(ent & 0x0000FFFFFFFFF000UL);
            l3[i3] = (pa & 0x0000FFFFFFFFF000UL) | flags | PTE_VALID | PTE_TABLE | PTE_AF | PTE_SH_ISH | PTE_ATTR_MEM;
        }
    }
    return 0;
}
