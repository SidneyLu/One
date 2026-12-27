#include <stdint.h>
#include <string.h>

#include "emu_internal.h"

/* NEON / Advanced SIMD subset (emu-13). Writes to Vn zero upper Z bytes. */

static inline uint64_t neon_get_lane(const uint8_t *v, unsigned esz, unsigned lane) {
    uint64_t val = 0;
    memcpy(&val, v + lane * esz, esz);
    return val;
}

static inline void neon_set_lane(uint8_t *v, unsigned esz, unsigned lane, uint64_t val) {
    memcpy(v + lane * esz, &val, esz);
}

static inline int64_t sext_u64(uint64_t v, unsigned bits) {
    if (bits >= 64u) return (int64_t)v;
    unsigned sh = 64u - bits;
    return ((int64_t)(v << sh)) >> sh;
}

int emu_exec_neon(one_emu_t *e, uint32_t insn) {
    a64_state_t *st = &e->st;
    int q = (int)((insn >> 30) & 1u);
    unsigned bytes = q ? 16u : 8u;
    unsigned size = (insn >> 22) & 3u;
    unsigned esz = 1u << size;
    unsigned lanes = bytes / esz;
    unsigned rd = insn & 0x1Fu;
    unsigned rn = (insn >> 5) & 0x1Fu;
    unsigned rm = (insn >> 16) & 0x1Fu;

    /* DUP Vd.T, Xn/Wn: 0Q00_1110_000_imm5_000011_Rn_Rd */
    if ((insn & 0xBFE0FC00u) == 0x0E000C00u) {
        unsigned imm5 = (insn >> 16) & 0x1Fu;
        unsigned ebytes = (imm5 & 1u) ? 1u : (imm5 & 2u) ? 2u : (imm5 & 4u) ? 4u : 8u;
        unsigned nl = bytes / ebytes;
        uint64_t gv = (rn == 31u) ? 0ULL : st->x[rn];
        uint8_t res[16]; memset(res, 0, sizeof(res));
        for (unsigned i = 0; i < nl; i++) neon_set_lane(res, ebytes, i, gv);
        memset(st->z[rd], 0, ONE_EMU_MAX_VL_BYTES);
        memcpy(st->z[rd], res, bytes);
        return 0;
    }

    /* UMOV Xd/Wd, Vn.T[idx]: 0Q00_1110_000_imm5_001111_Rn_Rd */
    if ((insn & 0xBFE0FC00u) == 0x0E003C00u) {
        unsigned imm5 = (insn >> 16) & 0x1Fu;
        unsigned ebytes = (imm5 & 1u) ? 1u : (imm5 & 2u) ? 2u : (imm5 & 4u) ? 4u : 8u;
        unsigned shift = (ebytes == 1u) ? 1u : (ebytes == 2u) ? 2u : (ebytes == 4u) ? 3u : 4u;
        unsigned idx = imm5 >> shift;
        uint64_t val = neon_get_lane(st->z[rn], ebytes, idx);
        if (rd != 31u) st->x[rd] = val;
        return 0;
    }

    /* Three same integer / logic: 0Q U 0_1110_size_1_Rm_opcode_1_Rn_Rd */
    if ((insn & 0x9F200400u) == 0x0E200400u) {
        unsigned u = (insn >> 29) & 1u;
        unsigned opcode = (insn >> 11) & 0x1Fu;
        uint8_t res[16]; memset(res, 0, sizeof(res));

        /* Bitwise logic (AND/BIC/ORR/ORN/EOR/BSL/BIT/BIF): opcode == 0x03 */
        if (opcode == 0x03u) {
            for (unsigned i = 0; i < bytes; i++) {
                uint8_t a = st->z[rn][i], b = st->z[rm][i], d = st->z[rd][i];
                if (!u) {
                    if (size == 0u) res[i] = a & b;       /* AND */
                    else if (size == 1u) res[i] = a & (uint8_t)~b; /* BIC */
                    else if (size == 2u) res[i] = a | b;  /* ORR */
                    else res[i] = a | (uint8_t)~b;        /* ORN */
                } else {
                    if (size == 0u) res[i] = a ^ b;       /* EOR */
                    else if (size == 1u) res[i] = (a & d) | (b & (uint8_t)~d); /* BSL */
                    else if (size == 2u) res[i] = (a & b) | (d & (uint8_t)~b); /* BIT */
                    else res[i] = (a & (uint8_t)~b) | (d & b); /* BIF */
                }
            }
            memset(st->z[rd], 0, ONE_EMU_MAX_VL_BYTES);
            memcpy(st->z[rd], res, bytes);
            return 0;
        }

        for (unsigned i = 0; i < lanes; i++) {
            uint64_t a = neon_get_lane(st->z[rn], esz, i);
            uint64_t b = neon_get_lane(st->z[rm], esz, i);
            uint64_t r = 0;
            if (opcode == 0x10u) { /* ADD / SUB */
                r = u ? (a - b) : (a + b);
            } else if (opcode == 0x13u && !u) { /* MUL */
                r = a * b;
            } else if (opcode == 0x01u) { /* SQADD / UQADD */
                if (!u) {
                    int64_t sa = sext_u64(a, esz * 8u), sb = sext_u64(b, esz * 8u);
                    int64_t maxv = (esz == 8u) ? INT64_MAX : ((1LL << (esz * 8u - 1u)) - 1LL);
                    int64_t minv = (esz == 8u) ? INT64_MIN : (-(1LL << (esz * 8u - 1u)));
                    if (sb > 0 && sa > maxv - sb) { r = (uint64_t)maxv; st->fpsr |= (1u << 27); }
                    else if (sb < 0 && sa < minv - sb) { r = (uint64_t)minv; st->fpsr |= (1u << 27); }
                    else r = (uint64_t)(sa + sb);
                } else {
                    uint64_t maxu = (esz == 8u) ? UINT64_MAX : ((1ULL << (esz * 8u)) - 1ULL);
                    if (a > maxu - b) { r = maxu; st->fpsr |= (1u << 27); }
                    else r = a + b;
                }
            } else if (opcode == 0x11u) { /* CMEQ / CMHI */
                r = u ? ((a == b) ? ~0ULL : 0ULL) : ((a > b) ? ~0ULL : 0ULL);
            } else if (opcode == 0x06u) { /* CMGT / CMHS */
                r = u ? ((a >= b) ? ~0ULL : 0ULL) : ((sext_u64(a, esz * 8u) > sext_u64(b, esz * 8u)) ? ~0ULL : 0ULL);
            } else {
                return 1;
            }
            neon_set_lane(res, esz, i, r);
        }
        memset(st->z[rd], 0, ONE_EMU_MAX_VL_BYTES);
        memcpy(st->z[rd], res, bytes);
        return 0;
    }

    /* Across lanes: ADDV (0Q10_1110_size_11000_11011_10_Rn_Rd) */
    if ((insn & 0xBF3FFC00u) == 0x0E31B800u) {
        uint64_t sum = 0;
        for (unsigned i = 0; i < lanes; i++) sum += neon_get_lane(st->z[rn], esz, i);
        memset(st->z[rd], 0, ONE_EMU_MAX_VL_BYTES);
        neon_set_lane(st->z[rd], esz, 0, sum);
        return 0;
    }

    return 1; /* fall through to scalar FP */
}
