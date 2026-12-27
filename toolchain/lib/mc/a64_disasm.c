#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "one_a64_disasm.h"

static int64_t sext(uint64_t v, int bits) {
    unsigned sh = 64u - (unsigned)bits;
    return (int64_t)(v << sh) >> sh;
}

static const char *reg_name(unsigned r, int sf, int allow_sp) {
    static const char *const xnames[32] = {
        "x0","x1","x2","x3","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15",
        "x16","x17","x18","x19","x20","x21","x22","x23","x24","x25","x26","x27","x28","x29","x30","xzr"
    };
    static const char *const wnames[32] = {
        "w0","w1","w2","w3","w4","w5","w6","w7","w8","w9","w10","w11","w12","w13","w14","w15",
        "w16","w17","w18","w19","w20","w21","w22","w23","w24","w25","w26","w27","w28","w29","w30","wzr"
    };
    if (r == 31 && allow_sp) return sf ? "sp" : "wsp";
    return sf ? xnames[r & 31u] : wnames[r & 31u];
}

static const char *cond_name(unsigned cond) {
    static const char *const names[16] = {
        "eq","ne","hs","lo","mi","pl","vs","vc","hi","ls","ge","lt","gt","le","al","nv"
    };
    return names[cond & 15u];
}

static void fmt_target(char *out, size_t sz, uint64_t target, one_sym_lookup_fn lookup, void *ctx) {
    if (lookup) {
        uint64_t off = 0;
        const char *name = lookup(ctx, target, &off);
        if (name && *name) {
            if (off) {
                snprintf(out, sz, "0x%llx <%s+0x%llx>", (unsigned long long)target, name, (unsigned long long)off);
            } else {
                snprintf(out, sz, "0x%llx <%s>", (unsigned long long)target, name);
            }
            return;
        }
    }
    snprintf(out, sz, "0x%llx", (unsigned long long)target);
}

static uint64_t ror_bits(uint64_t v, unsigned s, unsigned w) {
    s %= w;
    uint64_t m = (w == 64) ? ~0ULL : ((1ULL << w) - 1ULL);
    v &= m;
    return s ? (((v >> s) | (v << (w - s))) & m) : v;
}

static int decode_bit_masks(unsigned nbit, unsigned imms, unsigned immr, int sf, uint64_t *out) {
    unsigned bits = (nbit << 6) | (~imms & 0x3Fu);
    int len = -1;
    for (int i = 6; i >= 0; i--) {
        if ((bits >> i) & 1u) { len = i; break; }
    }
    if (len < 1) return -1;
    unsigned esize = 1u << (unsigned)len;
    unsigned levels = esize - 1u;
    if ((imms & levels) == levels) return -1;
    unsigned s = imms & levels;
    unsigned r = immr & levels;
    uint64_t welem = (s + 1u == 64u) ? ~0ULL : ((1ULL << (s + 1u)) - 1ULL);
    uint64_t pat = ror_bits(welem, r, esize);
    uint64_t res = 0;
    unsigned width = sf ? 64u : 32u;
    for (unsigned i = 0; i < width; i += esize) res |= pat << i;
    *out = res;
    return 0;
}

int one_a64_disasm(uint32_t insn, uint64_t pc, char *buf, size_t buf_size,
                   one_sym_lookup_fn sym_lookup, void *sym_ctx) {
    /* NOP */
    if (insn == 0xD503201Fu) {
        snprintf(buf, buf_size, "nop");
        return 0;
    }
    if (insn == 0xD503203Fu) { snprintf(buf, buf_size, "yield"); return 0; }
    if (insn == 0xD503205Fu) { snprintf(buf, buf_size, "wfe"); return 0; }
    if (insn == 0xD503207Fu) { snprintf(buf, buf_size, "wfi"); return 0; }
    if (insn == 0xD503209Fu) { snprintf(buf, buf_size, "sev"); return 0; }
    if (insn == 0xD50320BFu) { snprintf(buf, buf_size, "sevl"); return 0; }
    if ((insn & 0xFFFFF0FFu) == 0xD503305Fu) { snprintf(buf, buf_size, "clrex"); return 0; }
    if ((insn & 0xFFFFF0FFu) == 0xD50330DFu) { snprintf(buf, buf_size, "isb"); return 0; }
    if ((insn & 0xFFFFF0FFu) == 0xD503309Fu) { snprintf(buf, buf_size, "dsb\t#%u", (insn >> 8) & 15u); return 0; }
    if ((insn & 0xFFFFF0FFu) == 0xD50330BFu) { snprintf(buf, buf_size, "dmb\t#%u", (insn >> 8) & 15u); return 0; }

    /* ADR / ADRP */
    if ((insn & 0x1F000000u) == 0x10000000u) {
        int is_adrp = (int)((insn >> 31) & 1u);
        uint64_t imm21 = (((insn >> 5) & 0x7FFFFu) << 2) | ((insn >> 29) & 3u);
        int64_t imm = sext(imm21, 21);
        uint64_t target = is_adrp ? ((pc & ~0xFFFULL) + (uint64_t)(imm << 12)) : (pc + (uint64_t)imm);
        unsigned rd = insn & 31u;
        char tbuf[128];
        fmt_target(tbuf, sizeof(tbuf), target, sym_lookup, sym_ctx);
        snprintf(buf, buf_size, "%s\t%s, %s", is_adrp ? "adrp" : "adr", reg_name(rd, 1, 0), tbuf);
        return 0;
    }

    /* B / BL */
    if ((insn & 0x7C000000u) == 0x14000000u) {
        int is_bl = (int)((insn >> 31) & 1u);
        int64_t imm = sext(insn & 0x3FFFFFFu, 26) << 2;
        char tbuf[128];
        fmt_target(tbuf, sizeof(tbuf), pc + (uint64_t)imm, sym_lookup, sym_ctx);
        snprintf(buf, buf_size, "%s\t%s", is_bl ? "bl" : "b", tbuf);
        return 0;
    }

    /* B.cond */
    if ((insn & 0xFF000010u) == 0x54000000u) {
        int64_t imm = sext((insn >> 5) & 0x7FFFFu, 19) << 2;
        char tbuf[128];
        fmt_target(tbuf, sizeof(tbuf), pc + (uint64_t)imm, sym_lookup, sym_ctx);
        snprintf(buf, buf_size, "b.%s\t%s", cond_name(insn & 15u), tbuf);
        return 0;
    }

    /* CBZ / CBNZ */
    if ((insn & 0x7E000000u) == 0x34000000u) {
        int sf = (int)((insn >> 31) & 1u);
        int nz = (int)((insn >> 24) & 1u);
        int64_t imm = sext((insn >> 5) & 0x7FFFFu, 19) << 2;
        char tbuf[128];
        fmt_target(tbuf, sizeof(tbuf), pc + (uint64_t)imm, sym_lookup, sym_ctx);
        snprintf(buf, buf_size, "%s\t%s, %s", nz ? "cbnz" : "cbz", reg_name(insn & 31u, sf, 0), tbuf);
        return 0;
    }

    /* TBZ / TBNZ */
    if ((insn & 0x7E000000u) == 0x36000000u) {
        unsigned bit = (((insn >> 31) & 1u) << 5) | ((insn >> 19) & 31u);
        int nz = (int)((insn >> 24) & 1u);
        int64_t imm = sext((insn >> 5) & 0x3FFFu, 14) << 2;
        char tbuf[128];
        fmt_target(tbuf, sizeof(tbuf), pc + (uint64_t)imm, sym_lookup, sym_ctx);
        snprintf(buf, buf_size, "%s\t%s, #%u, %s", nz ? "tbnz" : "tbz", reg_name(insn & 31u, bit >= 32, 0), bit, tbuf);
        return 0;
    }

    /* BR / BLR / RET */
    if ((insn & 0xFE9FFC1Fu) == 0xD61F0000u) {
        unsigned opc = (insn >> 21) & 3u;
        unsigned rn = (insn >> 5) & 31u;
        if (opc == 0) { snprintf(buf, buf_size, "br\t%s", reg_name(rn, 1, 0)); return 0; }
        if (opc == 1) { snprintf(buf, buf_size, "blr\t%s", reg_name(rn, 1, 0)); return 0; }
        if (opc == 2) {
            if (rn == 30) snprintf(buf, buf_size, "ret");
            else snprintf(buf, buf_size, "ret\t%s", reg_name(rn, 1, 0));
            return 0;
        }
    }

    /* SVC / HVC / BRK / HLT */
    if ((insn & 0xFFE0001Fu) == 0xD4000001u) { snprintf(buf, buf_size, "svc\t#0x%x", (insn >> 5) & 0xFFFFu); return 0; }
    if ((insn & 0xFFE0001Fu) == 0xD4000002u) { snprintf(buf, buf_size, "hvc\t#0x%x", (insn >> 5) & 0xFFFFu); return 0; }
    if ((insn & 0xFFE0001Fu) == 0xD4200000u) { snprintf(buf, buf_size, "brk\t#0x%x", (insn >> 5) & 0xFFFFu); return 0; }
    if ((insn & 0xFFE0001Fu) == 0xD4400000u) { snprintf(buf, buf_size, "hlt\t#0x%x", (insn >> 5) & 0xFFFFu); return 0; }

    /* MOVZ / MOVN / MOVK */
    if ((insn & 0x1F800000u) == 0x12800000u) {
        int sf = (int)((insn >> 31) & 1u);
        unsigned opc = (insn >> 29) & 3u;
        unsigned hw = (insn >> 21) & 3u;
        uint64_t imm16 = (insn >> 5) & 0xFFFFu;
        unsigned rd = insn & 31u;
        unsigned sh = hw * 16u;
        if (opc == 2) { /* MOVZ -> alias mov */
            uint64_t val = imm16 << sh;
            if (hw == 0 || val != 0) {
                snprintf(buf, buf_size, "mov\t%s, #0x%llx                // =%llu",
                         reg_name(rd, sf, 0), (unsigned long long)val, (unsigned long long)val);
            } else {
                snprintf(buf, buf_size, "movz\t%s, #0x%llx, lsl #%u",
                         reg_name(rd, sf, 0), (unsigned long long)imm16, sh);
            }
            return 0;
        }
        if (opc == 0) { /* MOVN */
            uint64_t val = ~(imm16 << sh);
            if (!sf) val &= 0xFFFFFFFFULL;
            snprintf(buf, buf_size, "mov\t%s, #%lld", reg_name(rd, sf, 0), (long long)(sf ? (int64_t)val : (int32_t)val));
            return 0;
        }
        if (opc == 3) { /* MOVK */
            if (sh) snprintf(buf, buf_size, "movk\t%s, #0x%llx, lsl #%u", reg_name(rd, sf, 0), (unsigned long long)imm16, sh);
            else snprintf(buf, buf_size, "movk\t%s, #0x%llx", reg_name(rd, sf, 0), (unsigned long long)imm16);
            return 0;
        }
    }

    /* ADD / ADDS / SUB / SUBS (immediate) */
    if ((insn & 0x1F800000u) == 0x11000000u) {
        int sf = (int)((insn >> 31) & 1u);
        int sub = (int)((insn >> 30) & 1u);
        int s = (int)((insn >> 29) & 1u);
        unsigned sh = (insn >> 22) & 1u;
        unsigned imm12 = (insn >> 10) & 0xFFFu;
        unsigned rn = (insn >> 5) & 31u;
        unsigned rd = insn & 31u;
        if (s && rd == 31) {
            if (sh) snprintf(buf, buf_size, "%s\t%s, #0x%x, lsl #12", sub ? "cmp" : "cmn", reg_name(rn, sf, 1), imm12);
            else snprintf(buf, buf_size, "%s\t%s, #0x%x", sub ? "cmp" : "cmn", reg_name(rn, sf, 1), imm12);
            return 0;
        }
        if (!s && !sub && imm12 == 0 && sh == 0 && (rd == 31 || rn == 31)) {
            snprintf(buf, buf_size, "mov\t%s, %s", reg_name(rd, sf, 1), reg_name(rn, sf, 1));
            return 0;
        }
        const char *mn = sub ? (s ? "subs" : "sub") : (s ? "adds" : "add");
        if (sh) snprintf(buf, buf_size, "%s\t%s, %s, #0x%x, lsl #12", mn, reg_name(rd, sf, !s), reg_name(rn, sf, 1), imm12);
        else snprintf(buf, buf_size, "%s\t%s, %s, #0x%x", mn, reg_name(rd, sf, !s), reg_name(rn, sf, 1), imm12);
        return 0;
    }

    /* Logical (immediate) */
    if ((insn & 0x1F800000u) == 0x12000000u) {
        int sf = (int)((insn >> 31) & 1u);
        unsigned opc = (insn >> 29) & 3u;
        unsigned nbit = (insn >> 22) & 1u;
        unsigned immr = (insn >> 16) & 0x3Fu;
        unsigned imms = (insn >> 10) & 0x3Fu;
        unsigned rn = (insn >> 5) & 31u;
        unsigned rd = insn & 31u;
        uint64_t imm = 0;
        if (decode_bit_masks(nbit, imms, immr, sf, &imm) == 0) {
            if (opc == 3 && rd == 31) {
                snprintf(buf, buf_size, "tst\t%s, #0x%llx", reg_name(rn, sf, 0), (unsigned long long)imm);
                return 0;
            }
            static const char *const mns[4] = {"and","orr","eor","ands"};
            snprintf(buf, buf_size, "%s\t%s, %s, #0x%llx", mns[opc],
                     reg_name(rd, sf, opc != 3), reg_name(rn, sf, 0), (unsigned long long)imm);
            return 0;
        }
    }

    /* Logical (shifted register) */
    if ((insn & 0x1F000000u) == 0x0A000000u) {
        int sf = (int)((insn >> 31) & 1u);
        unsigned opc = (insn >> 29) & 3u;
        unsigned sh = (insn >> 22) & 3u;
        int nbit = (int)((insn >> 21) & 1u);
        unsigned rm = (insn >> 16) & 31u;
        unsigned imm6 = (insn >> 10) & 0x3Fu;
        unsigned rn = (insn >> 5) & 31u;
        unsigned rd = insn & 31u;
        static const char *const shs[4] = {"lsl","lsr","asr","ror"};
        if (opc == 1 && !nbit && rn == 31 && imm6 == 0 && sh == 0) {
            snprintf(buf, buf_size, "mov\t%s, %s", reg_name(rd, sf, 0), reg_name(rm, sf, 0));
            return 0;
        }
        if (opc == 1 && nbit && rn == 31 && imm6 == 0 && sh == 0) {
            snprintf(buf, buf_size, "mvn\t%s, %s", reg_name(rd, sf, 0), reg_name(rm, sf, 0));
            return 0;
        }
        if (opc == 3 && !nbit && rd == 31) {
            if (imm6) snprintf(buf, buf_size, "tst\t%s, %s, %s #%u", reg_name(rn, sf, 0), reg_name(rm, sf, 0), shs[sh], imm6);
            else snprintf(buf, buf_size, "tst\t%s, %s", reg_name(rn, sf, 0), reg_name(rm, sf, 0));
            return 0;
        }
        static const char *const mns[8] = {"and","bic","orr","orn","eor","eon","ands","bics"};
        const char *mn = mns[(opc << 1) | (unsigned)nbit];
        if (imm6) snprintf(buf, buf_size, "%s\t%s, %s, %s, %s #%u", mn, reg_name(rd, sf, 0), reg_name(rn, sf, 0), reg_name(rm, sf, 0), shs[sh], imm6);
        else snprintf(buf, buf_size, "%s\t%s, %s, %s", mn, reg_name(rd, sf, 0), reg_name(rn, sf, 0), reg_name(rm, sf, 0));
        return 0;
    }

    /* ADD/ADDS/SUB/SUBS (shifted register) */
    if ((insn & 0x1F200000u) == 0x0B000000u) {
        int sf = (int)((insn >> 31) & 1u);
        int sub = (int)((insn >> 30) & 1u);
        int s = (int)((insn >> 29) & 1u);
        unsigned sh = (insn >> 22) & 3u;
        unsigned rm = (insn >> 16) & 31u;
        unsigned imm6 = (insn >> 10) & 0x3Fu;
        unsigned rn = (insn >> 5) & 31u;
        unsigned rd = insn & 31u;
        static const char *const shs[4] = {"lsl","lsr","asr","???"};
        if (s && rd == 31) {
            if (imm6) snprintf(buf, buf_size, "%s\t%s, %s, %s #%u", sub ? "cmp" : "cmn", reg_name(rn, sf, 0), reg_name(rm, sf, 0), shs[sh], imm6);
            else snprintf(buf, buf_size, "%s\t%s, %s", sub ? "cmp" : "cmn", reg_name(rn, sf, 0), reg_name(rm, sf, 0));
            return 0;
        }
        const char *mn = sub ? (s ? "subs" : "sub") : (s ? "adds" : "add");
        if (imm6) snprintf(buf, buf_size, "%s\t%s, %s, %s, %s #%u", mn, reg_name(rd, sf, 0), reg_name(rn, sf, 0), reg_name(rm, sf, 0), shs[sh], imm6);
        else snprintf(buf, buf_size, "%s\t%s, %s, %s", mn, reg_name(rd, sf, 0), reg_name(rn, sf, 0), reg_name(rm, sf, 0));
        return 0;
    }

    /* Literal load: LDR / LDRSW */
    if ((insn & 0x3F000000u) == 0x18000000u) {
        unsigned opc = (insn >> 30) & 3u;
        int64_t imm = sext((insn >> 5) & 0x7FFFFu, 19) << 2;
        unsigned rt = insn & 31u;
        char tbuf[128];
        fmt_target(tbuf, sizeof(tbuf), pc + (uint64_t)imm, sym_lookup, sym_ctx);
        if (opc == 0) { snprintf(buf, buf_size, "ldr\t%s, %s", reg_name(rt, 0, 0), tbuf); return 0; }
        if (opc == 1) { snprintf(buf, buf_size, "ldr\t%s, %s", reg_name(rt, 1, 0), tbuf); return 0; }
        if (opc == 2) { snprintf(buf, buf_size, "ldrsw\t%s, %s", reg_name(rt, 1, 0), tbuf); return 0; }
    }

    /* Load/store unsigned immediate */
    if ((insn & 0x3B000000u) == 0x39000000u) {
        unsigned size = (insn >> 30) & 3u;
        unsigned opc = (insn >> 22) & 3u;
        unsigned imm = ((insn >> 10) & 0xFFFu) << size;
        unsigned rn = (insn >> 5) & 31u;
        unsigned rt = insn & 31u;
        const char *mn = NULL;
        int sf = (size == 3);
        if (opc == 0) mn = (size == 0) ? "strb" : (size == 1) ? "strh" : "str";
        else if (opc == 1) mn = (size == 0) ? "ldrb" : (size == 1) ? "ldrh" : "ldr";
        else if (opc == 2) { mn = (size == 0) ? "ldrsb" : (size == 1) ? "ldrsh" : "ldrsw"; sf = 1; }
        else if (opc == 3) { mn = (size == 0) ? "ldrsb" : (size == 1) ? "ldrsh" : NULL; sf = 0; }
        if (mn) {
            if (imm) snprintf(buf, buf_size, "%s\t%s, [%s, #0x%x]", mn, reg_name(rt, sf, 0), reg_name(rn, 1, 1), imm);
            else snprintf(buf, buf_size, "%s\t%s, [%s]", mn, reg_name(rt, sf, 0), reg_name(rn, 1, 1));
            return 0;
        }
    }

    /* LDP / STP */
    if ((insn & 0x3A000000u) == 0x28000000u) {
        unsigned opc = (insn >> 30) & 3u;
        unsigned mode = (insn >> 23) & 3u;
        int is_load = (int)((insn >> 22) & 1u);
        unsigned rt2 = (insn >> 10) & 31u;
        unsigned rn = (insn >> 5) & 31u;
        unsigned rt = insn & 31u;
        int sf = (opc == 2);
        unsigned scale = sf ? 3u : 2u;
        int64_t imm = sext((insn >> 15) & 0x7Fu, 7) << scale;
        const char *mn = (opc == 1) ? "ldpsw" : (is_load ? "ldp" : "stp");
        if (mode == 1) {
            snprintf(buf, buf_size, "%s\t%s, %s, [%s], #%lld", mn, reg_name(rt, sf || opc == 1, 0), reg_name(rt2, sf || opc == 1, 0), reg_name(rn, 1, 1), (long long)imm);
        } else if (mode == 3) {
            snprintf(buf, buf_size, "%s\t%s, %s, [%s, #%lld]!", mn, reg_name(rt, sf || opc == 1, 0), reg_name(rt2, sf || opc == 1, 0), reg_name(rn, 1, 1), (long long)imm);
        } else {
            if (imm) snprintf(buf, buf_size, "%s\t%s, %s, [%s, #%lld]", mn, reg_name(rt, sf || opc == 1, 0), reg_name(rt2, sf || opc == 1, 0), reg_name(rn, 1, 1), (long long)imm);
            else snprintf(buf, buf_size, "%s\t%s, %s, [%s]", mn, reg_name(rt, sf || opc == 1, 0), reg_name(rt2, sf || opc == 1, 0), reg_name(rn, 1, 1));
        }
        return 0;
    }

    snprintf(buf, buf_size, ".word\t0x%08x", insn);
    return -1;
}
