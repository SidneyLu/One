#include <stdint.h>
#include <string.h>

#include "emu_internal.h"

/* SVE / SVE2 scalable vector subset (emu-14). */

static inline unsigned sve_vl_bytes(const one_emu_t *e) {
    unsigned cfg_vl = (e->cfg.sve_vl >= 128u) ? (e->cfg.sve_vl / 8u) : 32u;
    unsigned len = (unsigned)(e->st.zcr_el1 & 0xFULL);
    unsigned vl = (len + 1u) * 16u;
    if (e->st.vl_bytes > 0 && e->st.vl_bytes < vl) vl = e->st.vl_bytes;
    if (cfg_vl < vl) vl = cfg_vl;
    if (vl == 0) vl = cfg_vl;
    if (vl > ONE_EMU_MAX_VL_BYTES) vl = ONE_EMU_MAX_VL_BYTES;
    return vl;
}

static inline int p_bit(const uint8_t *p, unsigned byte_idx) {
    return (int)((p[byte_idx >> 3] >> (byte_idx & 7u)) & 1u);
}

static inline void p_set(uint8_t *p, unsigned byte_idx, int v) {
    if (v) p[byte_idx >> 3] |= (uint8_t)(1u << (byte_idx & 7u));
    else   p[byte_idx >> 3] &= (uint8_t)~(1u << (byte_idx & 7u));
}

static void sve_set_pred_flags(a64_state_t *st, const uint8_t *pd, unsigned vl, unsigned esz) {
    int first = 0, any = 0, last = 0;
    for (unsigned off = 0; off < vl; off += esz) {
        int b = p_bit(pd, off);
        if (off == 0) first = b;
        if (b) any = 1;
        last = b;
    }
    uint32_t nzcv = 0;
    if (first) nzcv |= 8u; /* N */
    if (!any)  nzcv |= 4u; /* Z */
    if (!last) nzcv |= 2u; /* C */
    st->pstate = (st->pstate & 0x0FFFFFFFu) | (nzcv << 28);
}

static inline uint64_t z_get(const uint8_t *z, unsigned esz, unsigned idx) {
    uint64_t v = 0;
    memcpy(&v, z + idx * esz, esz);
    return v;
}

static inline void z_set(uint8_t *z, unsigned esz, unsigned idx, uint64_t v) {
    memcpy(z + idx * esz, &v, esz);
}

int emu_exec_sve(one_emu_t *e, uint32_t insn) {
    a64_state_t *st = &e->st;
    unsigned vl = sve_vl_bytes(e);
    unsigned size = (insn >> 22) & 3u;
    unsigned esz = 1u << size;
    unsigned elems = vl / esz;
    unsigned rd = insn & 0x1Fu;
    unsigned rn = (insn >> 5) & 0x1Fu;
    unsigned rm = (insn >> 16) & 0x1Fu;
    unsigned pg = (insn >> 10) & 7u;

    /* PTRUE Pd.<T>, #pattern: 0010_0101_size_011000_111000_pattern_0_Pd */
    if ((insn & 0xFF3FFE10u) == 0x2518E000u) {
        unsigned pd = insn & 0xFu;
        memset(st->p[pd], 0, ONE_EMU_MAX_VL_BYTES / 8);
        for (unsigned i = 0; i < elems; i++) p_set(st->p[pd], i * esz, 1);
        if ((insn >> 16) & 1u) sve_set_pred_flags(st, st->p[pd], vl, esz); /* PTRUES */
        return 0;
    }

    /* CNT{B,H,W,D} Xd: 0000_0100_size_100000_111000_pattern_Rd */
    if ((insn & 0xFF3FFC00u) == 0x0420E000u) {
        if (rd != 31u) st->x[rd] = elems;
        return 0;
    }

    /* INC{B,H,W,D} Xd: 0000_0100_size_110000_111000_pattern_Rd */
    if ((insn & 0xFF3FFC00u) == 0x0430E000u) {
        if (rd != 31u) st->x[rd] += elems;
        return 0;
    }

    /* WHILELT Pd.<T>, Xn, Xm: 0010_0101_size_1_Rm_0001_0_0_Rn_0_Pd */
    if ((insn & 0xFF20FE10u) == 0x25201400u) {
        unsigned pd = insn & 0xFu;
        int64_t a = (rn == 31u) ? 0 : (int64_t)st->x[rn];
        int64_t b = (rm == 31u) ? 0 : (int64_t)st->x[rm];
        memset(st->p[pd], 0, ONE_EMU_MAX_VL_BYTES / 8);
        int active = 1;
        for (unsigned i = 0; i < elems; i++) {
            int cond = active && ((a + (int64_t)i) < b);
            p_set(st->p[pd], i * esz, cond);
            if (!cond) active = 0;
        }
        sve_set_pred_flags(st, st->p[pd], vl, esz);
        return 0;
    }

    /* DUP Zd.<T>, Xn/Wn: 0000_0101_size_100000_001110_Rn_Zd */
    if ((insn & 0xFF3FFC00u) == 0x05203800u) {
        uint64_t gv = (rn == 31u) ? 0ULL : st->x[rn];
        memset(st->z[rd], 0, ONE_EMU_MAX_VL_BYTES);
        for (unsigned i = 0; i < elems; i++) z_set(st->z[rd], esz, i, gv);
        return 0;
    }

    /* ADD/SUB (vectors, unpredicated): 0000_0100_size_1_Zm_000000_Zn_Zd */
    if ((insn & 0xFF20FC00u) == 0x04200000u || (insn & 0xFF20FC00u) == 0x04200400u) {
        int is_sub = (int)((insn >> 10) & 1u);
        uint8_t res[ONE_EMU_MAX_VL_BYTES]; memset(res, 0, sizeof(res));
        for (unsigned i = 0; i < elems; i++) {
            uint64_t a = z_get(st->z[rn], esz, i);
            uint64_t b = z_get(st->z[rm], esz, i);
            z_set(res, esz, i, is_sub ? (a - b) : (a + b));
        }
        memset(st->z[rd], 0, ONE_EMU_MAX_VL_BYTES);
        memcpy(st->z[rd], res, vl);
        return 0;
    }

    /* UADDV Dd, Pg, Zn.<T>: 0000_0100_size_000001_001_Pg_Zn_Vd */
    if ((insn & 0xFF3FE000u) == 0x04012000u) {
        uint64_t sum = 0;
        for (unsigned i = 0; i < elems; i++) {
            if (p_bit(st->p[pg], i * esz)) sum += z_get(st->z[rn], esz, i);
        }
        memset(st->z[rd], 0, ONE_EMU_MAX_VL_BYTES);
        memcpy(st->z[rd], &sum, 8);
        return 0;
    }

    return 0; /* gracefully skip unimplemented SVE2 sub-ops */
}
