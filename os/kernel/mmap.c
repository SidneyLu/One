#include "kernel.h"

/* os-11: Virtual Memory Areas (VMA), mmap/munmap and brk support. */
#define MAX_VMAS 32
#define MMAP_BASE 0x0000000090000000UL
#define PAGE_SIZE 4096UL

typedef struct {
    uint64_t start;
    uint64_t len;
    int      prot;
    int      flags;
    int      active;
} vma_t;

static vma_t vmas[MAX_VMAS];
static uint64_t next_mmap_va = MMAP_BASE;

void mmap_init(void) {
    for (int i = 0; i < MAX_VMAS; i++) vmas[i].active = 0;
    next_mmap_va = MMAP_BASE;
}

uint64_t sys_mmap_anon(uint64_t len, int prot, int flags) {
    if (len == 0) return (uint64_t)(-22); /* EINVAL */
    len = (len + PAGE_SIZE - 1UL) & ~(PAGE_SIZE - 1UL);
    for (int i = 0; i < MAX_VMAS; i++) {
        if (!vmas[i].active) {
            vmas[i].start = next_mmap_va;
            vmas[i].len = len;
            vmas[i].prot = prot;
            vmas[i].flags = flags;
            vmas[i].active = 1;
            next_mmap_va += len;
            return vmas[i].start;
        }
    }
    return (uint64_t)(-12); /* ENOMEM */
}

int sys_munmap_range(uint64_t addr, uint64_t len) {
    for (int i = 0; i < MAX_VMAS; i++) {
        if (vmas[i].active && vmas[i].start == addr && vmas[i].len == len) {
            vmas[i].active = 0;
            return 0;
        }
    }
    return -22;
}
