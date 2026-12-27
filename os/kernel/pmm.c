#include "kernel.h"

#define RAM_BASE  0x40000000UL
#define RAM_SIZE  (128UL * 1024UL * 1024UL)
#define RAM_END   (RAM_BASE + RAM_SIZE)
#define PAGE_SIZE 4096UL

extern char __kernel_end[];

typedef struct free_page {
    struct free_page *next;
} free_page_t;

static free_page_t *free_list = NULL;
static uint64_t free_pages = 0;

static void mem_zero(void *dst, size_t n) {
    uint64_t *p = (uint64_t *)dst;
    size_t q = n / 8;
    for (size_t i = 0; i < q; i++) p[i] = 0;
}

void pmm_init(void) {
    uint64_t start = ((uint64_t)(uintptr_t)__kernel_end + PAGE_SIZE - 1UL) & ~(PAGE_SIZE - 1UL);
    free_list = NULL;
    free_pages = 0;
    for (uint64_t addr = start; addr + PAGE_SIZE <= RAM_END; addr += PAGE_SIZE) {
        free_page_t *fp = (free_page_t *)(uintptr_t)addr;
        fp->next = free_list;
        free_list = fp;
        free_pages++;
    }
    uint64_t mib = (free_pages * PAGE_SIZE) / (1024UL * 1024UL);
    kprintf("[mm] %llu MiB free\n", (unsigned long long)mib);
}

void *pmm_alloc(void) {
    if (!free_list) return NULL;
    free_page_t *fp = free_list;
    free_list = fp->next;
    free_pages--;
    mem_zero(fp, PAGE_SIZE);
    return (void *)fp;
}

void pmm_free(void *page) {
    if (!page) return;
    free_page_t *fp = (free_page_t *)page;
    fp->next = free_list;
    free_list = fp;
    free_pages++;
}

uint64_t pmm_free_count(void) {
    return free_pages;
}
