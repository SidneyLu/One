#include "kernel.h"

extern void fpu_enable_el1(void);
extern uint64_t fpu_read_id_pfr0(void);
extern uint64_t fpu_read_zcr_len(void);

static uint64_t max_vl_bits = 128UL;

void fpu_init(void) {
    fpu_enable_el1();
    uint64_t pfr0 = fpu_read_id_pfr0();
    int has_sve = ((pfr0 >> 32) & 0xFUL) != 0UL;
    if (has_sve) {
        uint64_t len = fpu_read_zcr_len();
        max_vl_bits = (len + 1UL) * 128UL;
    } else {
        max_vl_bits = 128UL;
    }
    kprintf("[fpu] lazy switching on, max vl %llu\n", (unsigned long long)max_vl_bits);
}

uint64_t fpu_max_vl_bits(void) {
    return max_vl_bits;
}
