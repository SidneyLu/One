#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emu_internal.h"

/* Semihosting operation numbers (docs/spec/platform.md §7.1). */
#define SEMI_SYS_WRITEC        0x03u
#define SEMI_SYS_WRITE0        0x04u
#define SEMI_SYS_EXIT          0x18u
#define SEMI_SYS_EXIT_EXTENDED 0x20u
#define ADP_STOPPED_APP_EXIT   0x20026ULL

static int64_t sext(uint64_t val, int bits) {
    uint64_t shift = 64u - (uint64_t)bits;
    return (int64_t)(val << shift) >> shift;
}

static uint64_t get_x(const a64_state_t *st, unsigned reg) {
    return (reg == 31) ? 0ULL : st->x[reg];
}

static void set_x(a64_state_t *st, unsigned reg, uint64_t val, int sf) {
    if (reg == 31) {
        return;
    }
    st->x[reg] = sf ? val : (uint64_t)(uint32_t)val;
}

static uint64_t get_sp(const a64_state_t *st) {
    return (st->pstate & 1u) ? st->sp_el1 : st->sp_el0;
}

static void set_sp(a64_state_t *st, uint64_t val) {
    if (st->pstate & 1u) {
        st->sp_el1 = val;
    } else {
        st->sp_el0 = val;
    }
}

static uint64_t get_xn_sp(const a64_state_t *st, unsigned reg) {
    return (reg == 31) ? get_sp(st) : st->x[reg];
}

static void set_xd_sp(a64_state_t *st, unsigned reg, uint64_t val, int sf) {
    uint64_t masked = sf ? val : (uint64_t)(uint32_t)val;
    if (reg == 31) {
        set_sp(st, masked);
    } else {
        st->x[reg] = masked;
    }
}

static uint32_t get_nzcv(const a64_state_t *st) {
    return (st->pstate >> 28) & 0xFu;
}

static void set_nzcv(a64_state_t *st, uint32_t nzcv) {
    st->pstate = (st->pstate & 0x0FFFFFFFu) | ((nzcv & 0xFu) << 28);
}

static uint64_t ror_bits(uint64_t val, unsigned shift, unsigned width) {
    shift %= width;
    if (shift == 0) {
        return (width == 64) ? val : (val & ((1ULL << width) - 1));
    }
    uint64_t mask = (width == 64) ? ~0ULL : ((1ULL << width) - 1);
    val &= mask;
    return ((val >> shift) | (val << (width - shift))) & mask;
}

static uint64_t replicate_bits(uint64_t pattern, unsigned esize, unsigned total_bits) {
    uint64_t res = 0;
    for (unsigned i = 0; i < total_bits; i += esize) {
        res |= pattern << i;
    }
    return res;
}

/* Arm ARM DecodeBitMasks(N, imms, immr, immediate). Returns 0 on success, -1 if undefined. */
static int decode_bit_masks(unsigned nbit, unsigned imms, unsigned immr, int immediate,
                            int sf, uint64_t *wmask_out, uint64_t *tmask_out) {
    unsigned bits = (nbit << 6) | (~imms & 0x3Fu);
    int len = -1;
    for (int i = 6; i >= 0; i--) {
        if ((bits >> i) & 1u) {
            len = i;
            break;
        }
    }
    if (len < 1) {
        return -1;
    }
    unsigned esize = 1u << (unsigned)len;
    unsigned levels = esize - 1u;
    if (immediate && (imms & levels) == levels) {
        return -1;
    }
    unsigned s = imms & levels;
    unsigned r = immr & levels;
    unsigned diff = (s - r) & levels;
    unsigned d = diff & levels;
    uint64_t welem = (s + 1u == 64u) ? ~0ULL : ((1ULL << (s + 1u)) - 1ULL);
    uint64_t telem = (d + 1u == 64u) ? ~0ULL : ((1ULL << (d + 1u)) - 1ULL);
    unsigned width = sf ? 64u : 32u;
    uint64_t wmask = replicate_bits(ror_bits(welem, r, esize), esize, width);
    uint64_t tmask = replicate_bits(telem, esize, width);
    if (wmask_out) {
        *wmask_out = wmask;
    }
    if (tmask_out) {
        *tmask_out = tmask;
    }
    return 0;
}

static uint64_t add_with_carry(uint64_t a, uint64_t b, int carry_in, int sf, uint32_t *nzcv_out) {
    if (sf) {
        unsigned __int128 usum = (unsigned __int128)a + (unsigned __int128)b + (unsigned __int128)(carry_in ? 1 : 0);
        uint64_t res = (uint64_t)usum;
        uint32_t n = (uint32_t)((res >> 63) & 1u);
        uint32_t z = (res == 0) ? 1u : 0u;
        uint32_t c = (usum >> 64) ? 1u : 0u;
        uint32_t v = (uint32_t)((((~(a ^ b)) & (a ^ res)) >> 63) & 1u);
        if (nzcv_out) {
            *nzcv_out = (n << 3) | (z << 2) | (c << 1) | v;
        }
        return res;
    } else {
        uint32_t a32 = (uint32_t)a;
        uint32_t b32 = (uint32_t)b;
        uint64_t usum = (uint64_t)a32 + (uint64_t)b32 + (uint64_t)(carry_in ? 1 : 0);
        uint32_t res = (uint32_t)usum;
        uint32_t n = (res >> 31) & 1u;
        uint32_t z = (res == 0) ? 1u : 0u;
        uint32_t c = (usum >> 32) ? 1u : 0u;
        uint32_t v = (((~(a32 ^ b32)) & (a32 ^ res)) >> 31) & 1u;
        if (nzcv_out) {
            *nzcv_out = (n << 3) | (z << 2) | (c << 1) | v;
        }
        return (uint64_t)res;
    }
}

static uint64_t shift_reg_val(uint64_t val, unsigned shift_type, unsigned amount, int sf) {
    if (!sf) {
        uint32_t v = (uint32_t)val;
        amount &= 31u;
        switch (shift_type) {
        case 0: return (uint64_t)(v << amount);
        case 1: return (uint64_t)(v >> amount);
        case 2: return (uint64_t)(uint32_t)((int32_t)v >> amount);
        case 3: return amount ? (uint64_t)((v >> amount) | (v << (32u - amount))) : (uint64_t)v;
        default: return (uint64_t)v;
        }
    }
    amount &= 63u;
    switch (shift_type) {
    case 0: return val << amount;
    case 1: return val >> amount;
    case 2: return (uint64_t)((int64_t)val >> amount);
    case 3: return amount ? ((val >> amount) | (val << (64u - amount))) : val;
    default: return val;
    }
}

static uint64_t extend_reg_val(uint64_t val, unsigned option, unsigned shift, int sf) {
    uint64_t ext = 0;
    switch (option) {
    case 0: ext = (uint64_t)(uint8_t)val; break;            /* UXTB */
    case 1: ext = (uint64_t)(uint16_t)val; break;           /* UXTH */
    case 2: ext = (uint64_t)(uint32_t)val; break;           /* UXTW */
    case 3: ext = val; break;                               /* UXTX */
    case 4: ext = (uint64_t)(int64_t)(int8_t)val; break;    /* SXTB */
    case 5: ext = (uint64_t)(int64_t)(int16_t)val; break;   /* SXTH */
    case 6: ext = (uint64_t)(int64_t)(int32_t)val; break;   /* SXTW */
    case 7: ext = val; break;                               /* SXTX */
    default: ext = val; break;
    }
    ext <<= shift;
    return sf ? ext : (uint64_t)(uint32_t)ext;
}

static int cond_holds(uint32_t nzcv, unsigned cond) {
    int n = (nzcv >> 3) & 1;
    int z = (nzcv >> 2) & 1;
    int c = (nzcv >> 1) & 1;
    int v = (nzcv >> 0) & 1;
    int result = 0;
    switch (cond >> 1) {
    case 0: result = z; break;
    case 1: result = c; break;
    case 2: result = n; break;
    case 3: result = v; break;
    case 4: result = (c && !z); break;
    case 5: result = (n == v); break;
    case 6: result = (n == v && !z); break;
    case 7: result = 1; break;
    default: result = 0; break;
    }
    if ((cond & 1u) && (cond != 0xFu)) {
        result = !result;
    }
    return result;
}

static int handle_semihosting(one_emu_t *e) {
    uint32_t op = (uint32_t)e->st.x[0];
    uint64_t param = e->st.x[1];

    switch (op) {
    case SEMI_SYS_WRITEC: {
        uint8_t ch = 0;
        if (emu_mem_read8(e, param, &ch) != ONE_EMU_OK) {
            return -1;
        }
        fputc((int)ch, stdout);
        fflush(stdout);
        e->st.x[0] = 0;
        return 0;
    }
    case SEMI_SYS_WRITE0: {
        uint64_t addr = param;
        uint64_t count = 0;
        for (;;) {
            uint8_t ch = 0;
            if (emu_mem_read8(e, addr++, &ch) != ONE_EMU_OK) {
                return -1;
            }
            if (ch == 0) {
                break;
            }
            fputc((int)ch, stdout);
            count++;
        }
        fflush(stdout);
        /* Match QEMU's semihosting SYS_WRITE0 return value in X0. */
        e->st.x[0] = count;
        return 0;
    }
    case SEMI_SYS_EXIT:
    case SEMI_SYS_EXIT_EXTENDED: {
        uint64_t reason = 0;
        uint64_t subcode = 0;
        if (emu_mem_read64(e, param, &reason) != ONE_EMU_OK ||
            emu_mem_read64(e, param + 8, &subcode) != ONE_EMU_OK) {
            return -1;
        }
        e->halted = 1;
        e->exit_code = (reason == ADP_STOPPED_APP_EXIT) ? (int)subcode : 1;
        return 0;
    }
    default:
        fprintf(stderr, "one-emu: error: unsupported semihosting op 0x%x at PC=0x%016llx\n",
                op, (unsigned long long)e->st.pc);
        return -1;
    }
}

static int unimpl(uint64_t pc, uint32_t insn) {
    fprintf(stderr, "one-emu: error: unimplemented instruction 0x%08x at PC=0x%016llx\n",
            insn, (unsigned long long)pc);
    return -1;
}

typedef struct {
    uint64_t x[31];
    uint64_t sp;
    uint32_t nzcv;
} trace_snap_t;

static void snap_state(trace_snap_t *s, const a64_state_t *st) {
    memcpy(s->x, st->x, sizeof(s->x));
    s->sp = get_sp(st);
    s->nzcv = get_nzcv(st);
}

static void emit_trace(FILE *fp, uint64_t pc, uint32_t insn, const trace_snap_t *before, const a64_state_t *after) {
    fprintf(fp, "%016llx %08x", (unsigned long long)pc, insn);
    for (int i = 0; i < 31; i++) {
        if (before->x[i] != after->x[i]) {
            fprintf(fp, " x%d=%016llx", i, (unsigned long long)after->x[i]);
        }
    }
    uint64_t sp_after = get_sp(after);
    if (before->sp != sp_after) {
        fprintf(fp, " sp=%016llx", (unsigned long long)sp_after);
    }
    uint32_t nzcv_after = get_nzcv(after);
    if (before->nzcv != nzcv_after) {
        fprintf(fp, " nzcv=%x", nzcv_after);
    }
    fputc('\n', fp);
}

static int exec_dp_imm(one_emu_t *e, uint64_t pc, uint32_t insn) {
    /* ADR / ADRP: [28:24]=10000 */
    if ((insn & 0x1F000000u) == 0x10000000u) {
        int is_adrp = (int)((insn >> 31) & 1u);
        uint64_t immlo = (insn >> 29) & 0x3u;
        uint64_t immhi = (insn >> 5) & 0x7FFFFu;
        int64_t imm = sext((immhi << 2) | immlo, 21);
        unsigned rd = insn & 0x1Fu;
        uint64_t base = is_adrp ? (pc & ~0xFFFULL) : pc;
        uint64_t off = is_adrp ? (uint64_t)(imm << 12) : (uint64_t)imm;
        set_x(&e->st, rd, base + off, 1);
        return 0;
    }

    /* ADD / ADDS / SUB / SUBS (immediate): [28:23]=100010 */
    if ((insn & 0x1F800000u) == 0x11000000u) {
        int sf = (int)((insn >> 31) & 1u);
        int sub = (int)((insn >> 30) & 1u);
        int setflags = (int)((insn >> 29) & 1u);
        unsigned sh = (insn >> 22) & 0x1u;
        uint64_t imm12 = (insn >> 10) & 0xFFFu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rd = insn & 0x1Fu;
        uint64_t imm = sh ? (imm12 << 12) : imm12;
        uint64_t op1 = get_xn_sp(&e->st, rn);
        uint64_t op2 = sub ? ~imm : imm;
        uint32_t nzcv = 0;
        uint64_t res = add_with_carry(op1, op2, sub, sf, &nzcv);
        if (setflags) {
            set_nzcv(&e->st, nzcv);
            set_x(&e->st, rd, res, sf);
        } else {
            set_xd_sp(&e->st, rd, res, sf);
        }
        return 0;
    }

    /* Logical (immediate): AND/ORR/EOR/ANDS, [28:23]=100100 */
    if ((insn & 0x1F800000u) == 0x12000000u) {
        int sf = (int)((insn >> 31) & 1u);
        unsigned opc = (insn >> 29) & 0x3u;
        unsigned nbit = (insn >> 22) & 0x1u;
        unsigned immr = (insn >> 16) & 0x3Fu;
        unsigned imms = (insn >> 10) & 0x3Fu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rd = insn & 0x1Fu;
        if (!sf && nbit) {
            return unimpl(pc, insn);
        }
        uint64_t imm = 0;
        if (decode_bit_masks(nbit, imms, immr, 1, sf, &imm, NULL) != 0) {
            return unimpl(pc, insn);
        }
        uint64_t op1 = get_x(&e->st, rn);
        uint64_t res = 0;
        switch (opc) {
        case 0: res = op1 & imm; set_xd_sp(&e->st, rd, res, sf); return 0;
        case 1: res = op1 | imm; set_xd_sp(&e->st, rd, res, sf); return 0;
        case 2: res = op1 ^ imm; set_xd_sp(&e->st, rd, res, sf); return 0;
        case 3: {
            res = op1 & imm;
            uint32_t n = sf ? (uint32_t)((res >> 63) & 1u) : (uint32_t)((res >> 31) & 1u);
            uint32_t z = (sf ? (res == 0) : ((uint32_t)res == 0)) ? 1u : 0u;
            set_nzcv(&e->st, (n << 3) | (z << 2));
            set_x(&e->st, rd, res, sf);
            return 0;
        }
        }
    }

    /* MOVN / MOVZ / MOVK: [28:23]=100101 */
    if ((insn & 0x1F800000u) == 0x12800000u) {
        int sf = (int)((insn >> 31) & 1u);
        unsigned opc = (insn >> 29) & 0x3u;
        unsigned hw = (insn >> 21) & 0x3u;
        uint64_t imm16 = (insn >> 5) & 0xFFFFu;
        unsigned rd = insn & 0x1Fu;
        unsigned pos = hw * 16u;
        if (!sf && hw >= 2) {
            return unimpl(pc, insn);
        }
        if (opc == 0) { /* MOVN */
            set_x(&e->st, rd, ~(imm16 << pos), sf);
            return 0;
        }
        if (opc == 2) { /* MOVZ */
            set_x(&e->st, rd, imm16 << pos, sf);
            return 0;
        }
        if (opc == 3) { /* MOVK */
            uint64_t cur = get_x(&e->st, rd);
            uint64_t mask = 0xFFFFULL << pos;
            set_x(&e->st, rd, (cur & ~mask) | (imm16 << pos), sf);
            return 0;
        }
        return unimpl(pc, insn);
    }

    /* Bitfield: SBFM / BFM / UBFM, [28:23]=100110 */
    if ((insn & 0x1F800000u) == 0x13000000u) {
        int sf = (int)((insn >> 31) & 1u);
        unsigned opc = (insn >> 29) & 0x3u;
        unsigned nbit = (insn >> 22) & 0x1u;
        unsigned immr = (insn >> 16) & 0x3Fu;
        unsigned imms = (insn >> 10) & 0x3Fu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rd = insn & 0x1Fu;
        if ((int)nbit != sf || opc > 2) {
            return unimpl(pc, insn);
        }
        uint64_t wmask = 0, tmask = 0;
        if (decode_bit_masks(nbit, imms, immr, 0, sf, &wmask, &tmask) != 0) {
            return unimpl(pc, insn);
        }
        unsigned width = sf ? 64u : 32u;
        uint64_t src = get_x(&e->st, rn);
        if (!sf) {
            src &= 0xFFFFFFFFULL;
        }
        uint64_t dst = (opc == 1) ? get_x(&e->st, rd) : 0ULL;
        if (!sf) {
            dst &= 0xFFFFFFFFULL;
        }
        uint64_t bot = (dst & ~wmask) | (ror_bits(src, immr, width) & wmask);
        uint64_t res = 0;
        if (opc == 0) { /* SBFM */
            uint64_t top = ((src >> imms) & 1u) ? ~0ULL : 0ULL;
            res = (top & ~tmask) | (bot & tmask);
        } else if (opc == 1) { /* BFM */
            res = (dst & ~tmask) | (bot & tmask);
        } else { /* UBFM */
            res = bot & tmask;
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }

    /* Extract: EXTR, [28:23]=100111 */
    if ((insn & 0x1F800000u) == 0x13800000u) {
        int sf = (int)((insn >> 31) & 1u);
        unsigned op21 = (insn >> 29) & 0x3u;
        unsigned nbit = (insn >> 22) & 0x1u;
        unsigned o0 = (insn >> 21) & 0x1u;
        unsigned rm = (insn >> 16) & 0x1Fu;
        unsigned lsb = (insn >> 10) & 0x3Fu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rd = insn & 0x1Fu;
        if (op21 != 0 || o0 != 0 || (int)nbit != sf || (!sf && lsb >= 32)) {
            return unimpl(pc, insn);
        }
        uint64_t hi = get_x(&e->st, rn);
        uint64_t lo = get_x(&e->st, rm);
        uint64_t res = 0;
        if (sf) {
            res = (lsb == 0) ? lo : ((lo >> lsb) | (hi << (64u - lsb)));
        } else {
            uint64_t concat = ((hi & 0xFFFFFFFFULL) << 32) | (lo & 0xFFFFFFFFULL);
            res = (uint32_t)(concat >> lsb);
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }

    return unimpl(pc, insn);
}

static int exec_branch_sys(one_emu_t *e, uint64_t pc, uint32_t insn, uint64_t *next_pc) {
    /* Unconditional branch: B / BL */
    if ((insn & 0x7C000000u) == 0x14000000u) {
        int is_link = (int)((insn >> 31) & 1u);
        int64_t imm = sext(insn & 0x3FFFFFFu, 26) << 2;
        uint64_t target = pc + (uint64_t)imm;
        if (is_link) {
            set_x(&e->st, 30, pc + 4, 1);
            if (e->ftrace) {
                emu_dbg_ftrace_call(e, pc, target);
            }
        }
        *next_pc = target;
        return 0;
    }

    /* Conditional branch: B.cond */
    if ((insn & 0xFF000010u) == 0x54000000u) {
        int64_t imm = sext((insn >> 5) & 0x7FFFFu, 19) << 2;
        unsigned cond = insn & 0xFu;
        int taken = cond_holds(get_nzcv(&e->st), cond);
        if (e->perf) emu_perf_branch(e, pc, taken);
        if (taken) {
            *next_pc = pc + (uint64_t)imm;
        }
        return 0;
    }

    /* Compare and branch: CBZ / CBNZ */
    if ((insn & 0x7E000000u) == 0x34000000u) {
        int sf = (int)((insn >> 31) & 1u);
        int is_nz = (int)((insn >> 24) & 1u);
        int64_t imm = sext((insn >> 5) & 0x7FFFFu, 19) << 2;
        unsigned rt = insn & 0x1Fu;
        uint64_t val = get_x(&e->st, rt);
        if (!sf) {
            val = (uint32_t)val;
        }
        int taken = is_nz ? (val != 0) : (val == 0);
        if (e->perf) emu_perf_branch(e, pc, taken);
        if (taken) {
            *next_pc = pc + (uint64_t)imm;
        }
        return 0;
    }

    /* Test and branch: TBZ / TBNZ */
    if ((insn & 0x7E000000u) == 0x36000000u) {
        unsigned bit_pos = (((insn >> 31) & 1u) << 5) | ((insn >> 19) & 0x1Fu);
        int is_nz = (int)((insn >> 24) & 1u);
        int64_t imm = sext((insn >> 5) & 0x3FFFu, 14) << 2;
        unsigned rt = insn & 0x1Fu;
        int bit = (int)((get_x(&e->st, rt) >> bit_pos) & 1u);
        int taken = is_nz ? bit : !bit;
        if (e->perf) emu_perf_branch(e, pc, taken);
        if (taken) {
            *next_pc = pc + (uint64_t)imm;
        }
        return 0;
    }

    /* Unconditional branch (register): BR / BLR / RET */
    if ((insn & 0xFE9FFC1Fu) == 0xD61F0000u) {
        unsigned opc = (insn >> 21) & 0x3u;
        unsigned rn = (insn >> 5) & 0x1Fu;
        uint64_t target = get_x(&e->st, rn);
        if (opc == 0) { /* BR */
            *next_pc = target;
            return 0;
        }
        if (opc == 2) { /* RET */
            if (e->ftrace) {
                emu_dbg_ftrace_ret(e, pc, target);
            }
            *next_pc = target;
            return 0;
        }
        if (opc == 1) { /* BLR */
            set_x(&e->st, 30, pc + 4, 1);
            if (e->ftrace) {
                emu_dbg_ftrace_call(e, pc, target);
            }
            *next_pc = target;
            return 0;
        }
    }

    /* Exception generation: SVC #imm16 */
    if ((insn & 0xFFE0001Fu) == 0xD4000001u) {
        if (e->user_mode) {
            return emu_user_syscall(e);
        }
        emu_take_exception(e, 0x15u, (insn >> 5) & 0xFFFFu, pc + 4, 0, 0);
        return 0;
    }

    /* Exception generation: BRK #imm16 */
    if ((insn & 0xFFE0001Fu) == 0xD4200000u) {
        emu_take_exception(e, 0x3Cu, (insn >> 5) & 0xFFFFu, pc, 0, 0);
        return 0;
    }

    /* Exception generation: HVC #imm16 (PSCI in emu-08) */
    if ((insn & 0xFFE0001Fu) == 0xD4000002u) {
        uint64_t fid = get_x(&e->st, 0);
        if (fid == 0x84000000ULL) { set_x(&e->st, 0, 0x00010000ULL, 1); return 0; } /* PSCI_VERSION */
        if (fid == 0x84000008ULL) { e->halted = 1; e->exit_code = 0; return 0; }   /* SYSTEM_OFF */
        if (fid == 0x84000009ULL) { e->halted = 1; e->exit_code = 0; return 0; }   /* SYSTEM_RESET */
        set_x(&e->st, 0, ~0ULL, 1); /* NOT_SUPPORTED */
        return 0;
    }

    /* Exception generation: HLT #imm16 */
    if ((insn & 0xFFE0001Fu) == 0xD4400000u) {
        uint32_t imm16 = (insn >> 5) & 0xFFFFu;
        unsigned el = (e->st.pstate >> 2) & 0x3u;
        if (imm16 == 0xF000u && (e->cfg.flags & ONE_EMU_F_SEMIHOSTING) && el == 1u) {
            return handle_semihosting(e);
        }
        return unimpl(pc, insn);
    }

    /* Hints (NOP, YIELD, WFE, WFI, SEV, SEVL, etc.) */
    if (insn == 0xD503207Fu) {
        e->in_wfi = 1;
        return 0;
    }
    if ((insn & 0xFFFFF01Fu) == 0xD503201Fu) {
        return 0;
    }

    /* Barriers (DMB, DSB, ISB) and CLREX */
    if ((insn & 0xFFFFF0FFu) == 0xD503305Fu) { /* CLREX */
        e->excl_valid = 0;
        return 0;
    }
    if ((insn & 0xFFFFF01Fu) == 0xD503301Fu) {
        return 0;
    }

    /* System instructions (ERET, MRS/MSR, SYS) */
    if (insn == 0xD69F03E0u || (insn & 0xFFC00000u) == 0xD5000000u) {
        return emu_exec_sys(e, pc, insn, next_pc);
    }

    if (!e->user_mode) {
        emu_take_exception(e, 0x00u, 0, pc, 0, 0);
        return 0;
    }
    return unimpl(pc, insn);
}

static int tr_data(one_emu_t *e, uint64_t va, int is_write, uint64_t *pa_out) {
    if (e->user_mode || !(e->st.sctlr_el1 & 1ULL)) {
        *pa_out = va;
        return 0;
    }
    unsigned el = (e->st.pstate >> 2) & 3u;
    uint32_t fsc = 0;
    if (emu_mmu_translate(e, va, is_write ? 1 : 0, el, pa_out, &fsc) != 0) {
        uint32_t ec = (el == 0u) ? 0x24u : 0x25u;
        uint32_t iss = ((uint32_t)(is_write ? 1 : 0) << 6) | fsc;
        emu_take_exception(e, ec, iss, e->st.pc, va, 0);
        return 1; /* trapped */
    }
    return 0;
}

static int mem_read_sized(one_emu_t *e, uint64_t addr, unsigned size, uint64_t *out) {
    uint64_t pa = addr;
    if (tr_data(e, addr, 0, &pa) != 0) return -2;
    if (e->perf) emu_perf_dmem(e, pa, 0);
    addr = pa;
    switch (size) {
    case 0: {
        uint8_t v = 0;
        if (emu_mem_read8(e, addr, &v) != ONE_EMU_OK) return -1;
        *out = v;
        return 0;
    }
    case 1: {
        uint16_t v = 0;
        if (emu_mem_read16(e, addr, &v) != ONE_EMU_OK) return -1;
        *out = v;
        return 0;
    }
    case 2: {
        uint32_t v = 0;
        if (emu_mem_read32(e, addr, &v) != ONE_EMU_OK) return -1;
        *out = v;
        return 0;
    }
    case 3:
        return emu_mem_read64(e, addr, out);
    default:
        return -1;
    }
}

static int mem_write_sized(one_emu_t *e, uint64_t addr, unsigned size, uint64_t val) {
    uint64_t pa = addr;
    if (tr_data(e, addr, 1, &pa) != 0) return -2;
    if (e->perf) emu_perf_dmem(e, pa, 1);
    addr = pa;
    switch (size) {
    case 0: return emu_mem_write8(e, addr, (uint8_t)val);
    case 1: return emu_mem_write16(e, addr, (uint16_t)val);
    case 2: return emu_mem_write32(e, addr, (uint32_t)val);
    case 3: return emu_mem_write64(e, addr, val);
    default: return -1;
    }
}

static int do_ldst_single(one_emu_t *e, uint64_t addr, unsigned size, unsigned opc, unsigned rt) {
    if (opc == 0) { /* STR / STRB / STRH */
        int r = mem_write_sized(e, addr, size, get_x(&e->st, rt));
        return (r == -2) ? 0 : r;
    }
    if (opc == 1) { /* LDR / LDRB / LDRH */
        uint64_t v = 0;
        int r = mem_read_sized(e, addr, size, &v);
        if (r == -2) return 0;
        if (r != 0) return -1;
        set_x(&e->st, rt, v, size == 3);
        return 0;
    }
    if (opc == 2 || opc == 3) { /* LDRS* / PRFM */
        if (size == 2 && opc == 3) {
            return 0; /* PRFM */
        }
        int sf = (opc == 2) ? 1 : 0;
        uint64_t v = 0;
        int r = mem_read_sized(e, addr, size, &v);
        if (r == -2) return 0;
        if (r != 0) return -1;
        if (size == 0) {
            set_x(&e->st, rt, (uint64_t)(int64_t)(int8_t)v, sf);
            return 0;
        }
        if (size == 1) {
            set_x(&e->st, rt, (uint64_t)(int64_t)(int16_t)v, sf);
            return 0;
        }
        if (size == 2 && opc == 2) {
            set_x(&e->st, rt, (uint64_t)(int64_t)(int32_t)v, 1);
            return 0;
        }
    }
    return -1;
}

static int exec_load_store(one_emu_t *e, uint64_t pc, uint32_t insn) {
    /* Load register (literal): [29:24]=011000 */
    if ((insn & 0x3F000000u) == 0x18000000u) {
        unsigned opc = (insn >> 30) & 0x3u;
        int64_t imm = sext((insn >> 5) & 0x7FFFFu, 19) << 2;
        unsigned rt = insn & 0x1Fu;
        uint64_t addr = pc + (uint64_t)imm;
        if (opc == 0) { /* LDR Wt */
            uint32_t v = 0;
            if (emu_mem_read32(e, addr, &v) != ONE_EMU_OK) return -1;
            set_x(&e->st, rt, v, 0);
            return 0;
        }
        if (opc == 1) { /* LDR Xt */
            uint64_t v = 0;
            if (emu_mem_read64(e, addr, &v) != ONE_EMU_OK) return -1;
            set_x(&e->st, rt, v, 1);
            return 0;
        }
        if (opc == 2) { /* LDRSW Xt */
            uint32_t v = 0;
            if (emu_mem_read32(e, addr, &v) != ONE_EMU_OK) return -1;
            set_x(&e->st, rt, (uint64_t)(int64_t)(int32_t)v, 1);
            return 0;
        }
        return 0; /* PRFM */
    }

    /* Load/store register pair: LDP/STP/LDPSW/LDNP/STNP, [29:25]=10100 */
    if ((insn & 0x3A000000u) == 0x28000000u) {
        unsigned opc = (insn >> 30) & 0x3u;
        unsigned mode = (insn >> 23) & 0x3u;
        int is_load = (int)((insn >> 22) & 0x1u);
        unsigned rt2 = (insn >> 10) & 0x1Fu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rt = insn & 0x1Fu;
        if (opc == 3 || (opc == 1 && !is_load)) {
            return unimpl(pc, insn);
        }
        unsigned scale = (opc == 2) ? 3u : 2u;
        int64_t imm = sext((insn >> 15) & 0x7Fu, 7) << scale;
        uint64_t base = get_xn_sp(&e->st, rn);
        uint64_t addr = (mode == 1) ? base : (base + (uint64_t)imm);
        uint64_t step = 1ULL << scale;

        if (is_load) {
            uint64_t v1 = 0, v2 = 0;
            if (mem_read_sized(e, addr, scale, &v1) != 0 ||
                mem_read_sized(e, addr + step, scale, &v2) != 0) {
                return -1;
            }
            if (opc == 1) { /* LDPSW */
                set_x(&e->st, rt, (uint64_t)(int64_t)(int32_t)v1, 1);
                set_x(&e->st, rt2, (uint64_t)(int64_t)(int32_t)v2, 1);
            } else {
                int sf = (opc == 2) ? 1 : 0;
                set_x(&e->st, rt, v1, sf);
                set_x(&e->st, rt2, v2, sf);
            }
        } else {
            uint64_t v1 = get_x(&e->st, rt);
            uint64_t v2 = get_x(&e->st, rt2);
            if (mem_write_sized(e, addr, scale, v1) != 0 ||
                mem_write_sized(e, addr + step, scale, v2) != 0) {
                return -1;
            }
        }
        if (mode == 1 || mode == 3) {
            set_xd_sp(&e->st, rn, base + (uint64_t)imm, 1);
        }
        return 0;
    }

    /* Load/store exclusive, ordered, and CAS: [29:24]=001000 */
    if ((insn & 0x3F000000u) == 0x08000000u) {
        unsigned size = (insn >> 30) & 0x3u;
        int o2 = (int)((insn >> 23) & 0x1u);
        int is_load = (int)((insn >> 22) & 0x1u);
        int o1 = (int)((insn >> 21) & 0x1u);
        unsigned rs = (insn >> 16) & 0x1Fu;
        unsigned rt2 = (insn >> 10) & 0x1Fu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rt = insn & 0x1Fu;
        uint64_t addr = get_xn_sp(&e->st, rn);

        if (!o2 && !o1) { /* LDXR/LDAXR/STXR/STLXR */
            if (is_load) {
                uint64_t v = 0;
                if (mem_read_sized(e, addr, size, &v) != 0) return -1;
                set_x(&e->st, rt, v, size == 3);
                e->excl_valid = 1;
                e->excl_addr = addr;
                e->excl_size = size;
                return 0;
            } else {
                int ok = (e->excl_valid && e->excl_addr == addr && e->excl_size == size);
                e->excl_valid = 0;
                if (ok) {
                    if (mem_write_sized(e, addr, size, get_x(&e->st, rt)) != 0) return -1;
                    set_x(&e->st, rs, 0, 0);
                } else {
                    set_x(&e->st, rs, 1, 0);
                }
                return 0;
            }
        }
        if (!o2 && o1 && (size == 2 || size == 3)) { /* LDXP/LDAXP/STXP/STLXP */
            uint64_t step = 1ULL << size;
            if (is_load) {
                uint64_t v1 = 0, v2 = 0;
                if (mem_read_sized(e, addr, size, &v1) != 0 ||
                    mem_read_sized(e, addr + step, size, &v2) != 0) return -1;
                set_x(&e->st, rt, v1, size == 3);
                set_x(&e->st, rt2, v2, size == 3);
                e->excl_valid = 1;
                e->excl_addr = addr;
                e->excl_size = size + 1u;
                return 0;
            } else {
                int ok = (e->excl_valid && e->excl_addr == addr && e->excl_size == size + 1u);
                e->excl_valid = 0;
                if (ok) {
                    if (mem_write_sized(e, addr, size, get_x(&e->st, rt)) != 0 ||
                        mem_write_sized(e, addr + step, size, get_x(&e->st, rt2)) != 0) return -1;
                    set_x(&e->st, rs, 0, 0);
                } else {
                    set_x(&e->st, rs, 1, 0);
                }
                return 0;
            }
        }
        if (o2 && !o1) { /* LDAR/LDLAR/STLR/STLLR */
            if (is_load) {
                uint64_t v = 0;
                if (mem_read_sized(e, addr, size, &v) != 0) return -1;
                set_x(&e->st, rt, v, size == 3);
                return 0;
            } else {
                return mem_write_sized(e, addr, size, get_x(&e->st, rt));
            }
        }
        if (o2 && o1) { /* CAS / CASA / CASL / CASAL */
            uint64_t old = 0;
            if (mem_read_sized(e, addr, size, &old) != 0) return -1;
            uint64_t mask = (size == 3) ? ~0ULL : ((1ULL << (8u << size)) - 1ULL);
            uint64_t cmp = get_x(&e->st, rs) & mask;
            if (old == cmp) {
                if (mem_write_sized(e, addr, size, get_x(&e->st, rt) & mask) != 0) return -1;
            }
            set_x(&e->st, rs, old, size == 3);
            return 0;
        }
        return unimpl(pc, insn);
    }

    /* LDAPR (B/H/W/X): [29:10]=111000 101 11111 1100 00 */
    if ((insn & 0x3FFFFC00u) == 0x38BFC000u) {
        unsigned size = (insn >> 30) & 0x3u;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rt = insn & 0x1Fu;
        uint64_t v = 0;
        if (mem_read_sized(e, get_xn_sp(&e->st, rn), size, &v) != 0) return -1;
        set_x(&e->st, rt, v, size == 3);
        return 0;
    }

    /* Load/store register (unsigned immediate): [29:24]=111001 */
    if ((insn & 0x3B000000u) == 0x39000000u) {
        unsigned size = (insn >> 30) & 0x3u;
        unsigned opc = (insn >> 22) & 0x3u;
        uint64_t imm12 = (insn >> 10) & 0xFFFu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rt = insn & 0x1Fu;
        uint64_t addr = get_xn_sp(&e->st, rn) + (imm12 << size);
        if (do_ldst_single(e, addr, size, opc, rt) == 0) {
            return 0;
        }
    }

    /* Load/store register (unscaled, pre/post-index, regoff, LSE atomic): [29:24]=111000 */
    if ((insn & 0x3B000000u) == 0x38000000u) {
        unsigned size = (insn >> 30) & 0x3u;
        unsigned opc = (insn >> 22) & 0x3u;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rt = insn & 0x1Fu;
        uint64_t base = get_xn_sp(&e->st, rn);

        if (((insn >> 21) & 0x1u) == 0) {
            int64_t imm9 = sext((insn >> 12) & 0x1FFu, 9);
            unsigned idx_mode = (insn >> 10) & 0x3u;
            uint64_t addr = (idx_mode == 1) ? base : (base + (uint64_t)imm9);
            if (do_ldst_single(e, addr, size, opc, rt) != 0) {
                return unimpl(pc, insn);
            }
            if (idx_mode == 1 || idx_mode == 3) {
                set_xd_sp(&e->st, rn, base + (uint64_t)imm9, 1);
            }
            return 0;
        } else {
            unsigned low2 = (insn >> 10) & 0x3u;
            if (low2 == 2) { /* Register offset */
                unsigned rm = (insn >> 16) & 0x1Fu;
                unsigned option = (insn >> 13) & 0x7u;
                unsigned sbit = (insn >> 12) & 0x1u;
                unsigned shift = sbit ? size : 0u;
                uint64_t offset = extend_reg_val(get_x(&e->st, rm), option, shift, 1);
                if (do_ldst_single(e, base + offset, size, opc, rt) == 0) {
                    return 0;
                }
            } else if (low2 == 0) { /* LSE atomic memory operations */
                unsigned rs = (insn >> 16) & 0x1Fu;
                int o3 = (int)((insn >> 15) & 0x1u);
                unsigned aopc = (insn >> 12) & 0x7u;
                uint64_t old = 0;
                if (mem_read_sized(e, base, size, &old) != 0) return -1;
                unsigned bits = 8u << size;
                uint64_t mask = (size == 3) ? ~0ULL : ((1ULL << bits) - 1ULL);
                uint64_t val = get_x(&e->st, rs) & mask;
                uint64_t res = 0;
                if (o3 == 0) {
                    int64_t sold = sext(old, (int)bits);
                    int64_t sval = sext(val, (int)bits);
                    switch (aopc) {
                    case 0: res = old + val; break;                        /* LDADD */
                    case 1: res = old & ~val; break;                       /* LDCLR */
                    case 2: res = old ^ val; break;                        /* LDEOR */
                    case 3: res = old | val; break;                        /* LDSET */
                    case 4: res = (sold > sval) ? old : val; break;        /* LDSMAX */
                    case 5: res = (sold < sval) ? old : val; break;        /* LDSMIN */
                    case 6: res = (old > val) ? old : val; break;          /* LDUMAX */
                    case 7: res = (old < val) ? old : val; break;          /* LDUMIN */
                    }
                } else if (aopc == 0) {                                    /* SWP */
                    res = val;
                } else {
                    return unimpl(pc, insn);
                }
                if (mem_write_sized(e, base, size, res & mask) != 0) return -1;
                /* Match QEMU 6.2 reference oracle: LDSMAXB/H and LDSMINB/H sign-extend
                 * the returned old value to 32 bits (zero-extended to 64). */
                uint64_t ret = (o3 == 0 && (aopc == 4 || aopc == 5) && size < 2)
                                   ? (uint64_t)(uint32_t)sext(old, (int)bits)
                                   : old;
                set_x(&e->st, rt, ret, size == 3);
                return 0;
            }
        }
    }

    return unimpl(pc, insn);
}

static int exec_dp_1src(one_emu_t *e, uint64_t pc, uint32_t insn) {
    int sf = (int)((insn >> 31) & 1u);
    unsigned opcode2 = (insn >> 16) & 0x1Fu;
    unsigned opcode = (insn >> 10) & 0x3Fu;
    unsigned rn = (insn >> 5) & 0x1Fu;
    unsigned rd = insn & 0x1Fu;
    if (opcode2 != 0) {
        return unimpl(pc, insn);
    }
    uint64_t src = get_x(&e->st, rn);
    if (!sf) {
        src = (uint32_t)src;
    }
    uint64_t res = 0;
    switch (opcode) {
    case 0: { /* RBIT */
        unsigned width = sf ? 64u : 32u;
        for (unsigned i = 0; i < width; i++) {
            res = (res << 1) | ((src >> i) & 1u);
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }
    case 1: { /* REV16 */
        unsigned bytes = sf ? 8u : 4u;
        for (unsigned i = 0; i < bytes; i += 2) {
            uint64_t b0 = (src >> (i * 8)) & 0xFFu;
            uint64_t b1 = (src >> ((i + 1) * 8)) & 0xFFu;
            res |= (b0 << ((i + 1) * 8)) | (b1 << (i * 8));
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }
    case 2: { /* REV32 (sf=1) / REV (sf=0) */
        unsigned words = sf ? 2u : 1u;
        for (unsigned w = 0; w < words; w++) {
            uint32_t v = (uint32_t)(src >> (w * 32));
            uint32_t r = ((v & 0xFFu) << 24) | ((v & 0xFF00u) << 8) |
                         ((v >> 8) & 0xFF00u) | ((v >> 24) & 0xFFu);
            res |= ((uint64_t)r) << (w * 32);
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }
    case 3: { /* REV (sf=1) */
        if (!sf) return unimpl(pc, insn);
        for (unsigned i = 0; i < 8; i++) {
            res |= ((src >> (i * 8)) & 0xFFu) << ((7 - i) * 8);
        }
        set_x(&e->st, rd, res, 1);
        return 0;
    }
    case 4: { /* CLZ */
        unsigned width = sf ? 64u : 32u;
        unsigned count = 0;
        for (int i = (int)width - 1; i >= 0; i--) {
            if ((src >> (unsigned)i) & 1u) break;
            count++;
        }
        set_x(&e->st, rd, count, sf);
        return 0;
    }
    case 5: { /* CLS */
        unsigned width = sf ? 64u : 32u;
        unsigned sign = (unsigned)((src >> (width - 1)) & 1u);
        unsigned count = 0;
        for (int i = (int)width - 2; i >= 0; i--) {
            if (((src >> (unsigned)i) & 1u) != sign) break;
            count++;
        }
        set_x(&e->st, rd, count, sf);
        return 0;
    }
    default:
        return unimpl(pc, insn);
    }
}

static int exec_dp_2src(one_emu_t *e, uint64_t pc, uint32_t insn) {
    int sf = (int)((insn >> 31) & 1u);
    unsigned rm = (insn >> 16) & 0x1Fu;
    unsigned opcode = (insn >> 10) & 0x3Fu;
    unsigned rn = (insn >> 5) & 0x1Fu;
    unsigned rd = insn & 0x1Fu;
    uint64_t a = get_x(&e->st, rn);
    uint64_t b = get_x(&e->st, rm);
    if (!sf) {
        a = (uint32_t)a;
        b = (uint32_t)b;
    }
    uint64_t res = 0;
    switch (opcode) {
    case 2: /* UDIV */
        if (b == 0) {
            res = 0;
        } else if (sf) {
            res = a / b;
        } else {
            res = (uint32_t)a / (uint32_t)b;
        }
        break;
    case 3: /* SDIV */
        if (b == 0) {
            res = 0;
        } else if (sf) {
            int64_t sa = (int64_t)a, sb = (int64_t)b;
            res = (sa == INT64_MIN && sb == -1) ? (uint64_t)INT64_MIN : (uint64_t)(sa / sb);
        } else {
            int32_t sa = (int32_t)(uint32_t)a, sb = (int32_t)(uint32_t)b;
            res = (sa == INT32_MIN && sb == -1) ? (uint32_t)INT32_MIN : (uint32_t)(sa / sb);
        }
        break;
    case 8: /* LSLV */
        res = shift_reg_val(a, 0, (unsigned)b, sf);
        break;
    case 9: /* LSRV */
        res = shift_reg_val(a, 1, (unsigned)b, sf);
        break;
    case 10: /* ASRV */
        res = shift_reg_val(a, 2, (unsigned)b, sf);
        break;
    case 11: /* RORV */
        res = shift_reg_val(a, 3, (unsigned)b, sf);
        break;
    default:
        return unimpl(pc, insn);
    }
    set_x(&e->st, rd, res, sf);
    return 0;
}

static int exec_dp_3src(one_emu_t *e, uint64_t pc, uint32_t insn) {
    int sf = (int)((insn >> 31) & 1u);
    unsigned op54 = (insn >> 29) & 0x3u;
    unsigned op31 = (insn >> 21) & 0x7u;
    unsigned rm = (insn >> 16) & 0x1Fu;
    int o0 = (int)((insn >> 15) & 0x1u);
    unsigned ra = (insn >> 10) & 0x1Fu;
    unsigned rn = (insn >> 5) & 0x1Fu;
    unsigned rd = insn & 0x1Fu;
    if (op54 != 0) {
        return unimpl(pc, insn);
    }
    uint64_t a = get_x(&e->st, rn);
    uint64_t b = get_x(&e->st, rm);
    uint64_t acc = get_x(&e->st, ra);

    if (op31 == 0) { /* MADD / MSUB */
        uint64_t prod = a * b;
        uint64_t res = o0 ? (acc - prod) : (acc + prod);
        set_x(&e->st, rd, res, sf);
        return 0;
    }
    if (!sf) {
        return unimpl(pc, insn);
    }
    if (op31 == 1) { /* SMADDL / SMSUBL */
        int64_t prod = (int64_t)(int32_t)(uint32_t)a * (int64_t)(int32_t)(uint32_t)b;
        uint64_t res = o0 ? (acc - (uint64_t)prod) : (acc + (uint64_t)prod);
        set_x(&e->st, rd, res, 1);
        return 0;
    }
    if (op31 == 2 && o0 == 0) { /* SMULH */
        __int128 prod = (__int128)(int64_t)a * (__int128)(int64_t)b;
        set_x(&e->st, rd, (uint64_t)((unsigned __int128)prod >> 64), 1);
        return 0;
    }
    if (op31 == 5) { /* UMADDL / UMSUBL */
        uint64_t prod = (uint64_t)(uint32_t)a * (uint64_t)(uint32_t)b;
        uint64_t res = o0 ? (acc - prod) : (acc + prod);
        set_x(&e->st, rd, res, 1);
        return 0;
    }
    if (op31 == 6 && o0 == 0) { /* UMULH */
        unsigned __int128 prod = (unsigned __int128)a * (unsigned __int128)b;
        set_x(&e->st, rd, (uint64_t)(prod >> 64), 1);
        return 0;
    }
    return unimpl(pc, insn);
}

static int exec_dp_reg(one_emu_t *e, uint64_t pc, uint32_t insn) {
    int sf = (int)((insn >> 31) & 1u);
    unsigned shift_type = (insn >> 22) & 0x3u;
    unsigned rm = (insn >> 16) & 0x1Fu;
    unsigned imm6 = (insn >> 10) & 0x3Fu;
    unsigned rn = (insn >> 5) & 0x1Fu;
    unsigned rd = insn & 0x1Fu;

    /* Logical (shifted register): [28:24]=01010 */
    if ((insn & 0x1F000000u) == 0x0A000000u) {
        unsigned opc = (insn >> 29) & 0x3u;
        int nbit = (int)((insn >> 21) & 1u);
        if (!sf && imm6 >= 32) {
            return unimpl(pc, insn);
        }
        uint64_t op1 = get_x(&e->st, rn);
        uint64_t op2 = shift_reg_val(get_x(&e->st, rm), shift_type, imm6, sf);
        if (nbit) {
            op2 = ~op2;
        }
        uint64_t res = 0;
        switch (opc) {
        case 0: res = op1 & op2; break;
        case 1: res = op1 | op2; break;
        case 2: res = op1 ^ op2; break;
        case 3: {
            res = op1 & op2;
            uint32_t n = sf ? (uint32_t)((res >> 63) & 1u) : (uint32_t)((res >> 31) & 1u);
            uint32_t z = (sf ? (res == 0) : ((uint32_t)res == 0)) ? 1u : 0u;
            set_nzcv(&e->st, (n << 3) | (z << 2));
            break;
        }
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }

    /* ADD / ADDS / SUB / SUBS (shifted register): [28:24]=01011, [21]=0 */
    if ((insn & 0x1F200000u) == 0x0B000000u && shift_type != 3) {
        int sub = (int)((insn >> 30) & 1u);
        int setflags = (int)((insn >> 29) & 1u);
        if (!sf && imm6 >= 32) {
            return unimpl(pc, insn);
        }
        uint64_t op1 = get_x(&e->st, rn);
        uint64_t op2 = shift_reg_val(get_x(&e->st, rm), shift_type, imm6, sf);
        if (sub) {
            op2 = ~op2;
        }
        uint32_t nzcv = 0;
        uint64_t res = add_with_carry(op1, op2, sub, sf, &nzcv);
        if (setflags) {
            set_nzcv(&e->st, nzcv);
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }

    /* ADD / ADDS / SUB / SUBS (extended register): [28:24]=01011, [21]=1 */
    if ((insn & 0x1F200000u) == 0x0B200000u && shift_type == 0) {
        int sub = (int)((insn >> 30) & 1u);
        int setflags = (int)((insn >> 29) & 1u);
        unsigned option = (insn >> 13) & 0x7u;
        unsigned imm3 = (insn >> 10) & 0x7u;
        if (imm3 > 4) {
            return unimpl(pc, insn);
        }
        uint64_t op1 = get_xn_sp(&e->st, rn);
        uint64_t op2 = extend_reg_val(get_x(&e->st, rm), option, imm3, sf);
        if (sub) {
            op2 = ~op2;
        }
        uint32_t nzcv = 0;
        uint64_t res = add_with_carry(op1, op2, sub, sf, &nzcv);
        if (setflags) {
            set_nzcv(&e->st, nzcv);
            set_x(&e->st, rd, res, sf);
        } else {
            set_xd_sp(&e->st, rd, res, sf);
        }
        return 0;
    }

    /* Add/subtract (with carry): ADC/ADCS/SBC/SBCS */
    if ((insn & 0x1FE0FC00u) == 0x1A000000u) {
        int sub = (int)((insn >> 30) & 1u);
        int setflags = (int)((insn >> 29) & 1u);
        uint64_t op1 = get_x(&e->st, rn);
        uint64_t op2 = get_x(&e->st, rm);
        if (sub) {
            op2 = ~op2;
        }
        int cin = (int)((get_nzcv(&e->st) >> 1) & 1u);
        uint32_t nzcv = 0;
        uint64_t res = add_with_carry(op1, op2, cin, sf, &nzcv);
        if (setflags) {
            set_nzcv(&e->st, nzcv);
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }

    /* Conditional compare: CCMN / CCMP (reg & imm) */
    if ((insn & 0x1FE00410u) == 0x1A400000u) {
        int sub = (int)((insn >> 30) & 1u);
        int is_imm = (int)((insn >> 11) & 1u);
        unsigned cond = (insn >> 12) & 0xFu;
        uint32_t nzcv_imm = insn & 0xFu;
        if (cond_holds(get_nzcv(&e->st), cond)) {
            uint64_t op1 = get_x(&e->st, rn);
            uint64_t op2 = is_imm ? (uint64_t)rm : get_x(&e->st, rm);
            if (sub) {
                op2 = ~op2;
            }
            uint32_t nzcv = 0;
            (void)add_with_carry(op1, op2, sub, sf, &nzcv);
            set_nzcv(&e->st, nzcv);
        } else {
            set_nzcv(&e->st, nzcv_imm);
        }
        return 0;
    }

    /* Conditional select: CSEL / CSINC / CSINV / CSNEG */
    if ((insn & 0x1FE00800u) == 0x1A800000u) {
        int op = (int)((insn >> 30) & 1u);
        int o2 = (int)((insn >> 10) & 1u);
        unsigned cond = (insn >> 12) & 0xFu;
        uint64_t res = 0;
        if (cond_holds(get_nzcv(&e->st), cond)) {
            res = get_x(&e->st, rn);
        } else {
            res = get_x(&e->st, rm);
            if (op) {
                res = ~res;
            }
            if (o2) {
                res = res + 1u;
            }
        }
        set_x(&e->st, rd, res, sf);
        return 0;
    }

    /* Data-processing (1 source) */
    if ((insn & 0x5FE00000u) == 0x5AC00000u) {
        return exec_dp_1src(e, pc, insn);
    }

    /* Data-processing (2 source) */
    if ((insn & 0x5FE00000u) == 0x1AC00000u) {
        return exec_dp_2src(e, pc, insn);
    }

    /* Data-processing (3 source) */
    if ((insn & 0x1F000000u) == 0x1B000000u) {
        return exec_dp_3src(e, pc, insn);
    }

    return unimpl(pc, insn);
}

static int step_one(one_emu_t *e) {
    if (!e->user_mode && e->dev) {
        if (e->in_wfi || (e->cntpct & 63ULL) == 0ULL) {
            emu_dev_update_timers(e);
            int irq = emu_dev_irq_pending(e);
            if (irq) e->in_wfi = 0;
            if (irq && !(e->st.pstate & (1u << 7))) {
                emu_take_exception(e, 0, 0, e->st.pc, 0, 1);
                e->st.pc = e->exc_next_pc;
                e->exc_taken = 0;
                return ONE_EMU_OK;
            }
        }
        if (e->in_wfi) {
            e->cntpct++;
            return ONE_EMU_OK;
        }
    }
    uint64_t pc = e->st.pc;
    uint64_t fetch_pa = pc;
    if (!e->user_mode && (e->st.sctlr_el1 & 1ULL)) {
        unsigned el = (e->st.pstate >> 2) & 3u;
        uint32_t fsc = 0;
        if (emu_mmu_translate(e, pc, 2, el, &fetch_pa, &fsc) != 0) {
            emu_take_exception(e, (el == 0u) ? 0x20u : 0x21u, fsc, pc, pc, 0);
            e->st.pc = e->exc_next_pc;
            e->exc_taken = 0;
            e->cntpct++;
            return ONE_EMU_OK;
        }
    }
    uint32_t insn = 0;
    if (emu_mem_read32(e, fetch_pa, &insn) != ONE_EMU_OK) {
        e->error = 1;
        return ONE_EMU_ERROR;
    }

    trace_snap_t before;
    memset(&before, 0, sizeof(before));
    if (e->trace_fp) {
        snap_state(&before, &e->st);
    }

    uint64_t next_pc = pc + 4;
    e->exc_taken = 0;
    int rc = 0;

    if (!e->user_mode && emu_check_cpacr_trap(e, pc, insn)) {
        e->st.pc = e->exc_next_pc;
        e->exc_taken = 0;
        e->insn_count++;
        e->cntpct++;
        return ONE_EMU_OK;
    }

    unsigned op0 = (insn >> 25) & 0xFu;

    if (op0 == 0x8u || op0 == 0x9u) {
        rc = exec_dp_imm(e, pc, insn);
    } else if (op0 == 0xAu || op0 == 0xBu) {
        rc = exec_branch_sys(e, pc, insn, &next_pc);
    } else if ((op0 & 0x5u) == 0x4u) {
        if (((insn >> 26) & 1u) && emu_exec_fp_ldst(e, insn) == 0) {
            rc = 0;
        } else {
            rc = exec_load_store(e, pc, insn);
        }
    } else if ((op0 & 0x7u) == 0x5u) {
        rc = exec_dp_reg(e, pc, insn);
    } else if (op0 == 0x2u) {
        rc = emu_exec_sve(e, insn);
    } else if ((op0 & 0x7u) == 0x7u) {
        if (emu_exec_neon(e, insn) == 0) rc = 0;
        else rc = emu_exec_fp_scalar(e, pc, insn);
    } else if (!e->user_mode) {
        emu_take_exception(e, 0x00u, 0, pc, 0, 0);
        rc = 0;
    } else {
        rc = unimpl(pc, insn);
    }

    if (rc != 0) {
        e->error = 1;
        return ONE_EMU_ERROR;
    }

    if (e->exc_taken) {
        e->st.pc = e->exc_next_pc;
        e->exc_taken = 0;
    } else {
        e->st.pc = next_pc;
    }
    e->insn_count++;
    e->cntpct++;

    if (e->itrace) {
        fprintf(stderr, "itrace: 0x%016llx: %08x\n", (unsigned long long)pc, insn);
    }

    if (e->trace_fp && !e->halted) {
        emit_trace(e->trace_fp, pc, insn, &before, &e->st);
    }

    return e->halted ? ONE_EMU_HALTED : ONE_EMU_OK;
}

const char *one_emu_version(void) {
    return "0.1.0";
}

one_emu_t *one_emu_create(const one_emu_config_t *cfg) {
    one_emu_t *e = (one_emu_t *)calloc(1, sizeof(*e));
    if (!e) {
        return NULL;
    }
    if (cfg) {
        e->cfg = *cfg;
    }
    e->ram_base = e->cfg.mem_base ? e->cfg.mem_base : ONE_EMU_DEFAULT_MEM_BASE;
    e->ram_size = e->cfg.mem_size ? e->cfg.mem_size : ONE_EMU_DEFAULT_MEM_SIZE;
    if (e->ram_size > ONE_EMU_MAX_MEM_SIZE) {
        fprintf(stderr, "one-emu: error: RAM size %llu exceeds maximum %llu\n",
                (unsigned long long)e->ram_size, (unsigned long long)ONE_EMU_MAX_MEM_SIZE);
        free(e);
        return NULL;
    }
    if (!(e->cfg.flags & ONE_EMU_F_DEVICES_ONLY)) {
        e->ram = (uint8_t *)calloc(1, (size_t)e->ram_size);
        if (!e->ram) {
            fprintf(stderr, "one-emu: error: failed to allocate %llu bytes of RAM\n",
                    (unsigned long long)e->ram_size);
            free(e);
            return NULL;
        }
    }
    if (!(e->cfg.flags & ONE_EMU_F_NO_DEVICES)) {
        emu_dev_init(e);
    }
    return e;
}

void one_emu_destroy(one_emu_t *e) {
    if (!e) {
        return;
    }
    emu_dev_free(e);
    emu_user_free(e);
    emu_dbg_free(e);
    free(e->ram);
    free(e);
}

void one_emu_reset(one_emu_t *e, uint64_t entry_pc) {
    if (!e) {
        return;
    }
    memset(&e->st, 0, sizeof(e->st));
    e->st.pc = entry_pc;
    e->st.pstate = ONE_EMU_RESET_PSTATE;
    e->halted = 0;
    e->exit_code = 0;
    e->error = 0;
    e->insn_count = 0;
    e->excl_valid = 0;
    e->excl_addr = 0;
    e->excl_size = 0;
}

int one_emu_step(one_emu_t *e, uint64_t n) {
    if (!e) {
        return ONE_EMU_ERROR;
    }
    if (e->cfg.flags & ONE_EMU_F_DEVICES_ONLY) {
        e->insn_count += n;
        return ONE_EMU_OK;
    }
    for (uint64_t i = 0; i < n; i++) {
        int rc = step_one(e);
        if (rc != ONE_EMU_OK) {
            return rc;
        }
    }
    return ONE_EMU_OK;
}

int one_emu_exit_code(one_emu_t *e) {
    return e ? e->exit_code : -1;
}

void one_emu_get_state(one_emu_t *e, a64_state_t *out) {
    if (!e || !out) {
        return;
    }
    *out = e->st;
}

void one_emu_set_state(one_emu_t *e, const a64_state_t *in) {
    if (!e || !in) {
        return;
    }
    e->st = *in;
}

void emu_set_trace(one_emu_t *e, FILE *fp) {
    if (e) {
        e->trace_fp = fp;
    }
}

void emu_set_itrace(one_emu_t *e, int enable) {
    if (e) {
        e->itrace = enable;
    }
}

void emu_set_ftrace(one_emu_t *e, int enable) {
    if (e) {
        e->ftrace = enable;
    }
}

void one_emu_raise_irq(one_emu_t *e, int intid) {
    (void)intid;
    if (e) emu_take_exception(e, 0, 0, e->st.pc, 0, 1);
}
