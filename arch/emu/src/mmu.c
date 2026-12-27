#include <stdio.h>

#include "emu_internal.h"

/* acc: 0 = read, 1 = write, 2 = exec */
int emu_mmu_translate_attr(one_emu_t *e, uint64_t va, int acc, unsigned el, uint64_t *pa_out, uint32_t *fsc_out, uint8_t *attr_out) {
    if (e->user_mode || !(e->st.sctlr_el1 & 1ULL)) {
        *pa_out = va;
        if (fsc_out) *fsc_out = 0;
        if (attr_out) *attr_out = 0;
        return 0;
    }

    int is_upper = (int)((va >> 63) & 1ULL);
    unsigned tsz = is_upper ? (unsigned)((e->st.tcr_el1 >> 16) & 0x3FULL)
                            : (unsigned)(e->st.tcr_el1 & 0x3FULL);
    unsigned va_bits = 64u - tsz;
    uint64_t ttbr = is_upper ? e->st.ttbr1_el1 : e->st.ttbr0_el1;
    uint64_t table_addr = ttbr & 0x0000FFFFFFFFF000ULL;

    /* Check canonical VA bits. */
    if (va_bits < 64u) {
        uint64_t hi = va >> va_bits;
        uint64_t expected = is_upper ? ((1ULL << (64u - va_bits)) - 1ULL) : 0ULL;
        if (hi != expected) {
            if (fsc_out) *fsc_out = 0x04u; /* Translation fault, level 0 */
            return -1;
        }
    }

    int start_level = (va_bits > 39u) ? 0 : (va_bits > 30u) ? 1 : 2;
    for (int level = start_level; level <= 3; level++) {
        unsigned shift = (unsigned)(12 + (3 - level) * 9);
        uint64_t idx = (va >> shift) & 0x1FFULL;
        uint64_t desc_addr = table_addr + idx * 8ULL;
        uint64_t desc = 0;
        if (one_emu_read_phys(e, desc_addr, &desc, 8) != ONE_EMU_OK) {
            if (fsc_out) *fsc_out = 0x04u | (uint32_t)level;
            return -1;
        }
        if ((desc & 1ULL) == 0) {
            if (fsc_out) *fsc_out = 0x04u | (uint32_t)level; /* Translation fault */
            return -1;
        }
        if (level < 3 && (desc & 2ULL) != 0) {
            table_addr = desc & 0x0000FFFFFFFFF000ULL;
            continue;
        }
        /* Block (L1/L2) or Page (L3) descriptor. */
        if (level == 0 || (level == 3 && (desc & 2ULL) == 0)) {
            if (fsc_out) *fsc_out = 0x04u | (uint32_t)level;
            return -1;
        }

        /* Access Flag check (AF = bit 10). */
        if (((desc >> 10) & 1ULL) == 0) {
            if (fsc_out) *fsc_out = 0x08u | (uint32_t)level; /* Access flag fault */
            return -1;
        }

        /* AP[2:1] permission check (bits 7:6). */
        unsigned ap = (unsigned)((desc >> 6) & 3ULL);
        int perm_ok = 1;
        if (acc == 0) { /* read */
            if (el == 0u && !(ap & 1u)) perm_ok = 0;
        } else if (acc == 1) { /* write */
            if (ap & 2u) perm_ok = 0;
            if (el == 0u && !(ap & 1u)) perm_ok = 0;
        } else { /* exec */
            int pxn = (int)((desc >> 53) & 1ULL);
            int uxn = (int)((desc >> 54) & 1ULL);
            if (el == 0u && (uxn || !(ap & 1u))) perm_ok = 0;
            if (el == 1u && (pxn || ((ap == 1u) && 1))) perm_ok = 0;
        }
        if (!perm_ok) {
            if (fsc_out) *fsc_out = 0x0Cu | (uint32_t)level; /* Permission fault */
            return -1;
        }

        uint64_t off_mask = (1ULL << shift) - 1ULL;
        uint64_t base_mask = 0x0000FFFFFFFFF000ULL & ~off_mask;
        *pa_out = (desc & base_mask) | (va & off_mask);
        if (fsc_out) *fsc_out = 0;
        if (attr_out) {
            unsigned attr_idx = (unsigned)((desc >> 2) & 7ULL);
            *attr_out = (uint8_t)((e->st.mair_el1 >> (attr_idx * 8u)) & 0xFFULL);
        }
        return 0;
    }

    if (fsc_out) *fsc_out = 0x04u;
    return -1;
}

int emu_mmu_translate(one_emu_t *e, uint64_t va, int acc, unsigned el, uint64_t *pa_out, uint32_t *fsc_out) {
    return emu_mmu_translate_attr(e, va, acc, el, pa_out, fsc_out, NULL);
}
