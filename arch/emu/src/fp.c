#include <math.h>
#include <stdint.h>
#include <string.h>

#include "emu_internal.h"

/* Scalar FP helpers (emu-12). Uses Vn = low 16 bytes of Zn; writes zero upper Z bits. */

static inline uint32_t get_s(const a64_state_t *st, unsigned r) {
    uint32_t v = 0;
    memcpy(&v, st->z[r], 4);
    return v;
}

static inline uint64_t get_d(const a64_state_t *st, unsigned r) {
    uint64_t v = 0;
    memcpy(&v, st->z[r], 8);
    return v;
}

static inline void set_s(a64_state_t *st, unsigned r, uint32_t v) {
    memset(st->z[r], 0, ONE_EMU_MAX_VL_BYTES);
    memcpy(st->z[r], &v, 4);
}

static inline void set_d(a64_state_t *st, unsigned r, uint64_t v) {
    memset(st->z[r], 0, ONE_EMU_MAX_VL_BYTES);
    memcpy(st->z[r], &v, 8);
}

static inline float u32_to_f32(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static inline uint32_t f32_to_u32(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static inline double u64_to_f64(uint64_t u) { double d; memcpy(&d, &u, 8); return d; }
static inline uint64_t f64_to_u64(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }

static inline double get_fp(const a64_state_t *st, unsigned r, int is_d) {
    return is_d ? u64_to_f64(get_d(st, r)) : (double)u32_to_f32(get_s(st, r));
}

static inline void set_fp(a64_state_t *st, unsigned r, int is_d, double v) {
    if (is_d) set_d(st, r, f64_to_u64(v));
    else      set_s(st, r, f32_to_u32((float)v));
}

static uint64_t expand_fp_imm8(uint32_t imm8, int is_d) {
    uint64_t sign = (imm8 >> 7) & 1u;
    uint64_t exp_hi = (imm8 >> 6) & 1u;
    uint64_t exp_lo = (imm8 >> 4) & 3u;
    uint64_t frac = imm8 & 0xFu;
    if (is_d) {
        uint64_t exp = ((exp_hi ^ 1u) << 10) | (exp_hi ? 0x3FCu : 0x000u) | exp_lo;
        return (sign << 63) | (exp << 52) | (frac << 48);
    } else {
        uint32_t exp = (uint32_t)(((exp_hi ^ 1u) << 7) | (exp_hi ? 0x7Cu : 0x00u) | exp_lo);
        return (uint64_t)((uint32_t)(sign << 31) | (exp << 23) | (uint32_t)(frac << 19));
    }
}

static void set_nzcv_bits(a64_state_t *st, uint32_t nzcv) {
    st->pstate = (st->pstate & 0x0FFFFFFFu) | ((nzcv & 0xFu) << 28);
}

static int fcond_holds(uint32_t pstate, unsigned cond) {
    int n = (int)((pstate >> 31) & 1u);
    int z = (int)((pstate >> 30) & 1u);
    int c = (int)((pstate >> 29) & 1u);
    int v = (int)((pstate >> 28) & 1u);
    int r = 0;
    switch (cond >> 1) {
    case 0: r = z; break;
    case 1: r = c; break;
    case 2: r = n; break;
    case 3: r = v; break;
    case 4: r = c && !z; break;
    case 5: r = (n == v); break;
    case 6: r = (n == v) && !z; break;
    case 7: r = 1; break;
    }
    return ((cond & 1u) && (cond != 15u)) ? !r : r;
}

static double fp_round_mode(double x, unsigned rm) {
    switch (rm) {
    case 0: return rint(x);   /* RN */
    case 1: return ceil(x);   /* RP */
    case 2: return floor(x);  /* RM */
    case 3: return trunc(x);  /* RZ */
    default: return rint(x);
    }
}

/* Arm canonical quiet NaN */
static double fp_qnan_or_op(double res, int is_d, uint32_t fpcr) {
    (void)fpcr;
    if (isnan(res)) {
        return is_d ? u64_to_f64(0x7FF8000000000000ULL) : (double)u32_to_f32(0x7FC00000u);
    }
    return res;
}

int emu_exec_fp_ldst(one_emu_t *e, uint32_t insn) {
    a64_state_t *st = &e->st;
    unsigned op0 = (insn >> 25) & 0xFu;
    /* Scalar FP load/store unsigned offset: 1111_1101_01.. */
    if ((insn & 0x3B000000u) == 0x39000000u && ((insn >> 26) & 1u)) {
        unsigned size = (insn >> 30) & 3u;
        unsigned opc = (insn >> 22) & 3u;
        unsigned imm12 = (insn >> 10) & 0xFFFu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rt = insn & 0x1Fu;
        unsigned bytes = 1u << ((opc & 2u) ? 4u : size);
        int is_load = (opc & 1u);
        uint64_t base = (rn == 31u) ? ((st->pstate & 1u) ? st->sp_el1 : st->sp_el0) : st->x[rn];
        uint64_t addr = base + (uint64_t)imm12 * bytes;
        if (is_load) {
            uint8_t buf[16]; memset(buf, 0, sizeof(buf));
            if (one_emu_read_phys(e, addr, buf, bytes) != ONE_EMU_OK) return -1;
            memset(st->z[rt], 0, ONE_EMU_MAX_VL_BYTES);
            memcpy(st->z[rt], buf, bytes);
        } else {
            if (one_emu_write_phys(e, addr, st->z[rt], bytes) != ONE_EMU_OK) return -1;
        }
        return 0;
    }
    /* FP LDP/STP (signed offset, pre/post): op0 == 0x6 / 0x7 with bit 26 = 1 */
    if ((op0 & 0x5u) == 0x4u && ((insn >> 26) & 1u) && ((insn >> 27) & 3u) == 1u) {
        unsigned opc = (insn >> 30) & 3u;
        unsigned mode = (insn >> 23) & 3u;
        int is_load = (int)((insn >> 22) & 1u);
        int64_t imm7 = (int64_t)((int32_t)((insn >> 15) & 0x7Fu) << 25) >> 25;
        unsigned rt2 = (insn >> 10) & 0x1Fu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rt = insn & 0x1Fu;
        unsigned bytes = (opc == 0u) ? 4u : (opc == 1u) ? 8u : 16u;
        uint64_t base = (rn == 31u) ? ((st->pstate & 1u) ? st->sp_el1 : st->sp_el0) : st->x[rn];
        int64_t off = imm7 * (int64_t)bytes;
        uint64_t addr = (mode == 1u) ? base : (uint64_t)((int64_t)base + off);
        if (is_load) {
            uint8_t b1[16] = {0}, b2[16] = {0};
            if (one_emu_read_phys(e, addr, b1, bytes) != ONE_EMU_OK ||
                one_emu_read_phys(e, addr + bytes, b2, bytes) != ONE_EMU_OK) return -1;
            memset(st->z[rt], 0, ONE_EMU_MAX_VL_BYTES);
            memset(st->z[rt2], 0, ONE_EMU_MAX_VL_BYTES);
            memcpy(st->z[rt], b1, bytes);
            memcpy(st->z[rt2], b2, bytes);
        } else {
            if (one_emu_write_phys(e, addr, st->z[rt], bytes) != ONE_EMU_OK ||
                one_emu_write_phys(e, addr + bytes, st->z[rt2], bytes) != ONE_EMU_OK) return -1;
        }
        if (mode == 1u || mode == 3u) {
            uint64_t nsp = (uint64_t)((int64_t)base + off);
            if (rn == 31u) { if (st->pstate & 1u) st->sp_el1 = nsp; else st->sp_el0 = nsp; }
            else st->x[rn] = nsp;
        }
        return 0;
    }
    return 1; /* not handled */
}

int emu_exec_fp_scalar(one_emu_t *e, uint64_t pc, uint32_t insn) {
    (void)pc;
    a64_state_t *st = &e->st;
    unsigned ftype = (insn >> 22) & 3u;
    int is_d = (ftype == 1u);
    unsigned rd = insn & 0x1Fu;
    unsigned rn = (insn >> 5) & 0x1Fu;
    unsigned rm = (insn >> 16) & 0x1Fu;
    unsigned ra = (insn >> 10) & 0x1Fu;

    /* 1. FP <-> GP conversions / FMOV (GP) */
    if ((insn & 0x5F20FC00u) == 0x1E200000u) {
        int sf = (int)((insn >> 31) & 1u);
        unsigned rmode = (insn >> 19) & 3u;
        unsigned opcode = (insn >> 16) & 7u;
        if (rmode == 0u && opcode == 6u) { /* FMOV Xd/Wd <- Dn/Sn */
            if (sf) st->x[rd] = get_d(st, rn);
            else if (rd != 31u) st->x[rd] = (uint64_t)get_s(st, rn);
            return 0;
        }
        if (rmode == 0u && opcode == 7u) { /* FMOV Dd/Sd <- Xn/Wn */
            uint64_t gv = (rn == 31u) ? 0ULL : st->x[rn];
            if (sf) set_d(st, rd, gv);
            else set_s(st, rd, (uint32_t)gv);
            return 0;
        }
        if (rmode == 0u && opcode == 2u) { /* SCVTF */
            int64_t sv = (rn == 31u) ? 0 : (sf ? (int64_t)st->x[rn] : (int64_t)(int32_t)st->x[rn]);
            set_fp(st, rd, is_d, (double)sv);
            return 0;
        }
        if (rmode == 0u && opcode == 3u) { /* UCVTF */
            uint64_t uv = (rn == 31u) ? 0ULL : (sf ? st->x[rn] : (uint64_t)(uint32_t)st->x[rn]);
            set_fp(st, rd, is_d, (double)uv);
            return 0;
        }
        if (opcode == 0u) { /* FCVT{N,P,M,Z}S */
            double x = get_fp(st, rn, is_d);
            double r = (rmode == 3u) ? trunc(x) : (rmode == 1u) ? ceil(x) : (rmode == 2u) ? floor(x) : rint(x);
            if (rd != 31u) st->x[rd] = sf ? (uint64_t)(int64_t)r : (uint64_t)(uint32_t)(int32_t)r;
            return 0;
        }
        if (opcode == 1u) { /* FCVT{N,P,M,Z}U */
            double x = get_fp(st, rn, is_d);
            double r = (rmode == 3u) ? trunc(x) : (rmode == 1u) ? ceil(x) : (rmode == 2u) ? floor(x) : rint(x);
            if (r < 0.0) r = 0.0;
            if (rd != 31u) st->x[rd] = sf ? (uint64_t)r : (uint64_t)(uint32_t)r;
            return 0;
        }
        return 0;
    }

    /* 2. FP immediate (FMOV #imm8) */
    if ((insn & 0xFF201FE0u) == 0x1E201000u) {
        unsigned imm8 = (insn >> 13) & 0xFFu;
        uint64_t bits = expand_fp_imm8(imm8, is_d);
        if (is_d) set_d(st, rd, bits);
        else      set_s(st, rd, (uint32_t)bits);
        return 0;
    }

    /* 3. FP data-processing (1 source): FMOV/FABS/FNEG/FSQRT/FCVT/FRINT* */
    if ((insn & 0xFF207C00u) == 0x1E204000u) {
        unsigned op = (insn >> 15) & 0x3Fu;
        double x = get_fp(st, rn, is_d);
        switch (op) {
        case 0x00: /* FMOV */ set_fp(st, rd, is_d, x); return 0;
        case 0x01: /* FABS */ set_fp(st, rd, is_d, fabs(x)); return 0;
        case 0x02: /* FNEG */ set_fp(st, rd, is_d, -x); return 0;
        case 0x03: /* FSQRT */ set_fp(st, rd, is_d, fp_qnan_or_op(sqrt(x), is_d, st->fpcr)); return 0;
        case 0x04: /* FCVT -> S */ set_s(st, rd, f32_to_u32((float)x)); return 0;
        case 0x05: /* FCVT -> D */ set_d(st, rd, f64_to_u64(x)); return 0;
        case 0x08: /* FRINTN */ set_fp(st, rd, is_d, rint(x)); return 0;
        case 0x09: /* FRINTP */ set_fp(st, rd, is_d, ceil(x)); return 0;
        case 0x0A: /* FRINTM */ set_fp(st, rd, is_d, floor(x)); return 0;
        case 0x0B: /* FRINTZ */ set_fp(st, rd, is_d, trunc(x)); return 0;
        case 0x0C: /* FRINTA */ set_fp(st, rd, is_d, round(x)); return 0;
        case 0x0E: /* FRINTX */ set_fp(st, rd, is_d, fp_round_mode(x, (st->fpcr >> 22) & 3u)); return 0;
        case 0x0F: /* FRINTI */ set_fp(st, rd, is_d, fp_round_mode(x, (st->fpcr >> 22) & 3u)); return 0;
        default: return 0;
        }
    }

    /* 4. FP compare: FCMP / FCMPE */
    if ((insn & 0xFF20FC07u) == 0x1E202000u) {
        double a = get_fp(st, rn, is_d);
        double b = ((insn >> 3) & 1u) ? 0.0 : get_fp(st, rm, is_d);
        if (isnan(a) || isnan(b)) {
            set_nzcv_bits(st, 0x3u); /* 0011 */
            if ((insn >> 4) & 1u) st->fpsr |= 1u; /* IOC */
        } else if (a == b) {
            set_nzcv_bits(st, 0x6u); /* 0110 */
        } else if (a < b) {
            set_nzcv_bits(st, 0x8u); /* 1000 */
        } else {
            set_nzcv_bits(st, 0x2u); /* 0010 */
        }
        return 0;
    }

    /* 5. FP conditional select: FCSEL */
    if ((insn & 0xFF200C00u) == 0x1E200C00u) {
        unsigned cond = (insn >> 12) & 0xFu;
        double v = fcond_holds(st->pstate, cond) ? get_fp(st, rn, is_d) : get_fp(st, rm, is_d);
        set_fp(st, rd, is_d, v);
        return 0;
    }

    /* 6. FP data-processing (2 source): FMUL/FDIV/FADD/FSUB/FMAX/FMIN/FNMUL */
    if ((insn & 0xFF200C00u) == 0x1E200800u) {
        unsigned op = (insn >> 12) & 0xFu;
        double a = get_fp(st, rn, is_d);
        double b = get_fp(st, rm, is_d);
        double r = 0.0;
        switch (op) {
        case 0: r = a * b; break;
        case 1: r = a / b; break;
        case 2: r = a + b; break;
        case 3: r = a - b; break;
        case 4: r = (isnan(a) || isnan(b)) ? NAN : (a > b ? a : b); break;
        case 5: r = (isnan(a) || isnan(b)) ? NAN : (a < b ? a : b); break;
        case 6: r = fmax(a, b); break; /* FMAXNM */
        case 7: r = fmin(a, b); break; /* FMINNM */
        case 8: r = -(a * b); break;   /* FNMUL */
        default: r = 0.0; break;
        }
        set_fp(st, rd, is_d, fp_qnan_or_op(r, is_d, st->fpcr));
        return 0;
    }

    /* 7. FP data-processing (3 source): FMADD/FMSUB/FNMADD/FNMSUB */
    if ((insn & 0xFF000000u) == 0x1F000000u) {
        int o1 = (int)((insn >> 21) & 1u);
        int o0 = (int)((insn >> 15) & 1u);
        double a = get_fp(st, rn, is_d);
        double b = get_fp(st, rm, is_d);
        double c = get_fp(st, ra, is_d);
        double r;
        if (!o1 && !o0)      r = fma(a, b, c);
        else if (!o1 && o0)  r = fma(-a, b, c);
        else if (o1 && !o0)  r = fma(-a, b, -c);
        else                 r = fma(a, b, -c);
        set_fp(st, rd, is_d, fp_qnan_or_op(r, is_d, st->fpcr));
        return 0;
    }

    return 0; /* gracefully ignore unimplemented FP/NEON sub-op for now */
}
