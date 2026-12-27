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
        case 0: return (uint64_t)(v << amount);                   /* LSL */
        case 1: return (uint64_t)(v >> amount);                   /* LSR */
        case 2: return (uint64_t)(uint32_t)((int32_t)v >> amount);/* ASR */
        case 3: return amount ? (uint64_t)((v >> amount) | (v << (32u - amount))) : (uint64_t)v; /* ROR */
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

static int cond_holds(uint32_t nzcv, unsigned cond) {
    int n = (nzcv >> 3) & 1;
    int z = (nzcv >> 2) & 1;
    int c = (nzcv >> 1) & 1;
    int v = (nzcv >> 0) & 1;
    int result = 0;
    switch (cond >> 1) {
    case 0: result = z; break;                /* EQ/NE */
    case 1: result = c; break;                /* CS/CC */
    case 2: result = n; break;                /* MI/PL */
    case 3: result = v; break;                /* VS/VC */
    case 4: result = (c && !z); break;        /* HI/LS */
    case 5: result = (n == v); break;         /* GE/LT */
    case 6: result = (n == v && !z); break;   /* GT/LE */
    case 7: result = 1; break;                /* AL/NV */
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
        return 0;
    }
    case SEMI_SYS_WRITE0: {
        uint64_t addr = param;
        for (;;) {
            uint8_t ch = 0;
            if (emu_mem_read8(e, addr++, &ch) != ONE_EMU_OK) {
                return -1;
            }
            if (ch == 0) {
                break;
            }
            fputc((int)ch, stdout);
        }
        fflush(stdout);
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

static int exec_dp_imm(one_emu_t *e, uint64_t pc, uint32_t insn, uint64_t *next_pc) {
    (void)next_pc;
    /* ADR: op=0, [28:24]=10000 */
    if ((insn & 0x9F000000u) == 0x10000000u) {
        uint64_t immlo = (insn >> 29) & 0x3u;
        uint64_t immhi = (insn >> 5) & 0x7FFFFu;
        int64_t imm = sext((immhi << 2) | immlo, 21);
        unsigned rd = insn & 0x1Fu;
        set_x(&e->st, rd, pc + (uint64_t)imm, 1);
        return 0;
    }

    /* MOVZ / MOVK: [28:23]=100101 */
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

    return unimpl(pc, insn);
}

static int exec_branch_sys(one_emu_t *e, uint64_t pc, uint32_t insn, uint64_t *next_pc) {
    /* Unconditional branch: B */
    if ((insn & 0xFC000000u) == 0x14000000u) {
        int64_t imm = sext(insn & 0x3FFFFFFu, 26) << 2;
        *next_pc = pc + (uint64_t)imm;
        return 0;
    }

    /* Conditional branch: B.cond */
    if ((insn & 0xFF000010u) == 0x54000000u) {
        int64_t imm = sext((insn >> 5) & 0x7FFFFu, 19) << 2;
        unsigned cond = insn & 0xFu;
        if (cond_holds(get_nzcv(&e->st), cond)) {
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
        if (taken) {
            *next_pc = pc + (uint64_t)imm;
        }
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

    return unimpl(pc, insn);
}

static int exec_load_store(one_emu_t *e, uint64_t pc, uint32_t insn) {
    /* Unsigned immediate offset: LDR/STR (32/64-bit) */
    if ((insn & 0x3B000000u) == 0x39000000u) {
        unsigned size = (insn >> 30) & 0x3u;
        unsigned opc = (insn >> 22) & 0x3u;
        uint64_t imm12 = (insn >> 10) & 0xFFFu;
        unsigned rn = (insn >> 5) & 0x1Fu;
        unsigned rt = insn & 0x1Fu;
        if ((size == 2 || size == 3) && (opc == 0 || opc == 1)) {
            uint64_t addr = get_xn_sp(&e->st, rn) + (imm12 << size);
            if (opc == 0) { /* STR */
                uint64_t val = get_x(&e->st, rt);
                if (size == 2) {
                    return emu_mem_write32(e, addr, (uint32_t)val);
                }
                return emu_mem_write64(e, addr, val);
            } else { /* LDR */
                if (size == 2) {
                    uint32_t v = 0;
                    if (emu_mem_read32(e, addr, &v) != ONE_EMU_OK) {
                        return -1;
                    }
                    set_x(&e->st, rt, v, 0);
                } else {
                    uint64_t v = 0;
                    if (emu_mem_read64(e, addr, &v) != ONE_EMU_OK) {
                        return -1;
                    }
                    set_x(&e->st, rt, v, 1);
                }
                return 0;
            }
        }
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

    /* Logical (shifted register): AND/ORR/EOR/ANDS, [28:24]=01010 */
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
        case 0: res = op1 & op2; break; /* AND / BIC */
        case 1: res = op1 | op2; break; /* ORR / ORN */
        case 2: res = op1 ^ op2; break; /* EOR / EON */
        case 3: {                       /* ANDS / BICS */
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

    return unimpl(pc, insn);
}

static int step_one(one_emu_t *e) {
    uint64_t pc = e->st.pc;
    uint32_t insn = 0;
    if (emu_mem_read32(e, pc, &insn) != ONE_EMU_OK) {
        e->error = 1;
        return ONE_EMU_ERROR;
    }

    trace_snap_t before;
    memset(&before, 0, sizeof(before));
    if (e->trace_fp) {
        snap_state(&before, &e->st);
    }

    uint64_t next_pc = pc + 4;
    unsigned op0 = (insn >> 25) & 0xFu;
    int rc = 0;

    if (op0 == 0x8u || op0 == 0x9u) {
        rc = exec_dp_imm(e, pc, insn, &next_pc);
    } else if (op0 == 0xAu || op0 == 0xBu) {
        rc = exec_branch_sys(e, pc, insn, &next_pc);
    } else if ((op0 & 0x5u) == 0x4u) {
        rc = exec_load_store(e, pc, insn);
    } else if ((op0 & 0x7u) == 0x5u) {
        rc = exec_dp_reg(e, pc, insn);
    } else {
        rc = unimpl(pc, insn);
    }

    if (rc != 0) {
        e->error = 1;
        return ONE_EMU_ERROR;
    }

    e->st.pc = next_pc;
    e->insn_count++;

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
    return e;
}

void one_emu_destroy(one_emu_t *e) {
    if (!e) {
        return;
    }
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

void one_emu_raise_irq(one_emu_t *e, int intid) {
    (void)e;
    (void)intid;
}

uint64_t one_emu_mmio(one_emu_t *e, uint64_t paddr, int size, int is_write, uint64_t wdata) {
    (void)e;
    (void)paddr;
    (void)size;
    (void)is_write;
    (void)wdata;
    return 0;
}

void one_emu_set_irq_line(one_emu_t *e, int intid, int level) {
    (void)e;
    (void)intid;
    (void)level;
}

int one_emu_irq_pending(one_emu_t *e) {
    (void)e;
    return 0;
}
