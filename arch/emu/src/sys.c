#include <stdio.h>

#include "emu_internal.h"

#define SYS_KEY(op0, op1, crn, crm, op2) \
    (((uint32_t)(op0) << 14) | ((uint32_t)(op1) << 11) | ((uint32_t)(crn) << 7) | \
     ((uint32_t)(crm) << 3) | (uint32_t)(op2))

#define CNTFRQ_HZ 62500000ULL

void emu_take_exception(one_emu_t *e, uint32_t ec, uint32_t iss, uint64_t ret_pc, uint64_t far, int is_irq) {
    unsigned cur_el = (e->st.pstate >> 2) & 3u;
    unsigned spsel = e->st.pstate & 1u;
    uint64_t vec_off = 0;

    if (cur_el == 0u) {
        vec_off = 0x400ULL;
    } else if (spsel == 0u) {
        vec_off = 0x000ULL;
    } else {
        vec_off = 0x200ULL;
    }
    if (is_irq) {
        vec_off += 0x80ULL;
    }

    e->st.spsr_el1 = (uint64_t)e->st.pstate;
    e->st.elr_el1 = ret_pc;
    if (!is_irq) {
        e->st.esr_el1 = ((uint64_t)(ec & 0x3Fu) << 26) | (1ULL << 25) | (uint64_t)(iss & 0x01FFFFFFu);
        if (ec == 0x20u || ec == 0x21u || ec == 0x24u || ec == 0x25u) {
            e->st.far_el1 = far;
        }
    }
    /* Enter EL1h with DAIF masked, preserving NZCV. */
    e->st.pstate = (e->st.pstate & 0xF0000000u) | 0x000003c5u;
    e->exc_taken = 1;
    e->exc_next_pc = e->st.vbar_el1 + vec_off;
    e->in_wfi = 0;
}

/* Check CPACR_EL1 FP/SIMD (FPEN) and SVE (ZEN) traps before executing instruction.
 * Returns 1 if trapped (exception already taken), 0 otherwise. */
int emu_check_cpacr_trap(one_emu_t *e, uint64_t pc, uint32_t insn) {
    unsigned cur_el = (e->st.pstate >> 2) & 3u;
    unsigned fpen = (unsigned)((e->st.cpacr_el1 >> 20) & 3u);
    unsigned zen = (unsigned)((e->st.cpacr_el1 >> 16) & 3u);
    int fp_trapped = (cur_el == 0u) ? (fpen != 3u) : ((fpen & 1u) == 0u);
    int sve_trapped = (cur_el == 0u) ? (zen != 3u) : ((zen & 1u) == 0u);

    /* SVE instructions: op0 [28:25] == 0010 (0x2) */
    if (((insn >> 25) & 0xFu) == 0x2u) {
        if (fp_trapped && !sve_trapped) {
            emu_take_exception(e, 0x07u, 0x01E00000u, pc, 0, 0);
            return 1;
        }
        if (sve_trapped) {
            emu_take_exception(e, 0x19u, 0u, pc, 0, 0);
            return 1;
        }
    }
    /* FP/SIMD data processing or loads/stores: op0 [27:25] == 111 (0x7) or V=1 ldst */
    if (((insn >> 25) & 0x7u) == 0x7u ||
        (((insn >> 25) & 0x5u) == 0x4u && ((insn >> 26) & 1u) == 1u &&
         ((insn >> 24) & 3u) <= 2u && ((insn >> 29) & 3u) != 3u)) {
        if (fp_trapped) {
            emu_take_exception(e, 0x07u, 0x01E00000u, pc, 0, 0);
            return 1;
        }
    }
    return 0;
}

static int sysreg_read(one_emu_t *e, uint32_t key, uint64_t *val_out) {
    unsigned el = (e->st.pstate >> 2) & 3u;
    switch (key) {
    case SYS_KEY(3,3,4,2,0):  *val_out = (uint64_t)(e->st.pstate & 0xF0000000u); return 0; /* NZCV */
    case SYS_KEY(3,3,4,2,1):  *val_out = (uint64_t)(e->st.pstate & 0x000003C0u); return 0; /* DAIF */
    case SYS_KEY(3,3,4,4,0):  *val_out = (uint64_t)e->st.fpcr; return 0; /* FPCR */
    case SYS_KEY(3,3,4,4,1):  *val_out = (uint64_t)e->st.fpsr; return 0; /* FPSR */
    case SYS_KEY(3,3,13,0,2): *val_out = e->st.tpidr_el0; return 0;
    case SYS_KEY(3,3,13,0,3): *val_out = e->st.tpidrro_el0; return 0;
    case SYS_KEY(3,3,14,0,0): *val_out = CNTFRQ_HZ; return 0;
    case SYS_KEY(3,3,14,0,1): *val_out = e->cntpct; return 0;
    case SYS_KEY(3,3,14,0,2): *val_out = e->cntpct; return 0;
    case SYS_KEY(3,3,14,2,0): *val_out = (uint64_t)(int64_t)(e->st.cntp_cval_el0 - e->cntpct); return 0;
    case SYS_KEY(3,3,14,2,1): {
        uint64_t ctl = e->st.cntp_ctl_el0 & 3ULL;
        if ((ctl & 1ULL) && e->cntpct >= e->st.cntp_cval_el0) ctl |= 4ULL;
        *val_out = ctl;
        return 0;
    }
    case SYS_KEY(3,3,14,2,2): *val_out = e->st.cntp_cval_el0; return 0;
    case SYS_KEY(3,3,14,3,0): *val_out = (uint64_t)(int64_t)(e->cntv_cval_el0 - e->cntpct); return 0;
    case SYS_KEY(3,3,14,3,1): {
        uint64_t ctl = e->cntv_ctl_el0 & 3ULL;
        if ((ctl & 1ULL) && e->cntpct >= e->cntv_cval_el0) ctl |= 4ULL;
        *val_out = ctl;
        return 0;
    }
    case SYS_KEY(3,3,14,3,2): *val_out = e->cntv_cval_el0; return 0;
    default: break;
    }

    if (el < 1u) return -1; /* EL1-only registers trap from EL0 */

    switch (key) {
    case SYS_KEY(3,0,0,0,0):  *val_out = 0x000f0510ULL; return 0; /* MIDR_EL1 */
    case SYS_KEY(3,0,0,0,5):  *val_out = 0x80000000ULL; return 0; /* MPIDR_EL1 */
    case SYS_KEY(3,0,0,4,0):  *val_out = (1ULL << 32) | 0x11ULL; return 0; /* ID_AA64PFR0_EL1 */
    case SYS_KEY(3,0,0,4,4):  *val_out = 1ULL; return 0; /* ID_AA64ZFR0_EL1 (SVE2) */
    case SYS_KEY(3,0,0,6,0):  *val_out = (2ULL << 20); return 0; /* ID_AA64ISAR0_EL1 (LSE) */
    case SYS_KEY(3,0,0,7,0):  *val_out = 1ULL; return 0; /* ID_AA64MMFR0_EL1 (PARange=1, TGran4=0) */
    case SYS_KEY(3,0,0,1,0):
    case SYS_KEY(3,0,0,1,1):
    case SYS_KEY(3,0,0,4,1):
    case SYS_KEY(3,0,0,5,0):
    case SYS_KEY(3,0,0,6,1):
    case SYS_KEY(3,0,0,7,1):
    case SYS_KEY(3,0,0,7,2):  *val_out = 0; return 0;
    case SYS_KEY(3,0,1,0,0):  *val_out = e->st.sctlr_el1; return 0;
    case SYS_KEY(3,0,1,0,2):  *val_out = e->st.cpacr_el1; return 0;
    case SYS_KEY(3,0,1,2,0):  *val_out = e->st.zcr_el1; return 0;
    case SYS_KEY(3,0,2,0,0):  *val_out = e->st.ttbr0_el1; return 0;
    case SYS_KEY(3,0,2,0,1):  *val_out = e->st.ttbr1_el1; return 0;
    case SYS_KEY(3,0,2,0,2):  *val_out = e->st.tcr_el1; return 0;
    case SYS_KEY(3,0,4,0,0):  *val_out = e->st.spsr_el1; return 0;
    case SYS_KEY(3,0,4,0,1):  *val_out = e->st.elr_el1; return 0;
    case SYS_KEY(3,0,4,1,0):  if ((e->st.pstate & 1u) == 0u) return -1; *val_out = e->st.sp_el0; return 0;
    case SYS_KEY(3,0,4,2,0):  *val_out = (uint64_t)(e->st.pstate & 1u); return 0; /* SPSel */
    case SYS_KEY(3,0,4,2,2):  *val_out = (uint64_t)(el << 2); return 0; /* CurrentEL */
    case SYS_KEY(3,0,5,2,0):  *val_out = e->st.esr_el1; return 0;
    case SYS_KEY(3,0,6,0,0):  *val_out = e->st.far_el1; return 0;
    case SYS_KEY(3,0,7,4,0):  *val_out = e->par_el1; return 0;
    case SYS_KEY(3,0,10,2,0): *val_out = e->st.mair_el1; return 0;
    case SYS_KEY(3,0,12,0,0): *val_out = e->st.vbar_el1; return 0;
    case SYS_KEY(3,0,13,0,1): *val_out = e->contextidr_el1; return 0;
    case SYS_KEY(3,0,13,0,4): *val_out = e->st.tpidr_el1; return 0;
    case SYS_KEY(3,0,14,1,0): *val_out = e->cntkctl_el1; return 0;
    default: return -1;
    }
}

static int sysreg_write(one_emu_t *e, uint32_t key, uint64_t val) {
    unsigned el = (e->st.pstate >> 2) & 3u;
    switch (key) {
    case SYS_KEY(3,3,4,2,0):
        e->st.pstate = (e->st.pstate & 0x0FFFFFFFu) | ((uint32_t)val & 0xF0000000u);
        return 0;
    case SYS_KEY(3,3,4,2,1):
        e->st.pstate = (e->st.pstate & ~0x000003C0u) | ((uint32_t)val & 0x000003C0u);
        return 0;
    case SYS_KEY(3,3,4,4,0): e->st.fpcr = (uint32_t)val; return 0;
    case SYS_KEY(3,3,4,4,1): e->st.fpsr = (uint32_t)val; return 0;
    case SYS_KEY(3,3,13,0,2): e->st.tpidr_el0 = val; return 0;
    case SYS_KEY(3,3,14,2,0): e->st.cntp_cval_el0 = e->cntpct + (uint64_t)(int64_t)(int32_t)val; return 0;
    case SYS_KEY(3,3,14,2,1): e->st.cntp_ctl_el0 = val & 3ULL; return 0;
    case SYS_KEY(3,3,14,2,2): e->st.cntp_cval_el0 = val; return 0;
    case SYS_KEY(3,3,14,3,0): e->cntv_cval_el0 = e->cntpct + (uint64_t)(int64_t)(int32_t)val; return 0;
    case SYS_KEY(3,3,14,3,1): e->cntv_ctl_el0 = val & 3ULL; return 0;
    case SYS_KEY(3,3,14,3,2): e->cntv_cval_el0 = val; return 0;
    default: break;
    }

    if (el < 1u) return -1;

    switch (key) {
    case SYS_KEY(3,0,1,0,0):  e->st.sctlr_el1 = val; emu_tlb_flush(); return 0;
    case SYS_KEY(3,0,1,0,2):  e->st.cpacr_el1 = val; return 0;
    case SYS_KEY(3,0,1,2,0):  e->st.zcr_el1 = val & 0xFULL; return 0;
    case SYS_KEY(3,0,2,0,0):  e->st.ttbr0_el1 = val; emu_tlb_flush(); return 0;
    case SYS_KEY(3,0,2,0,1):  e->st.ttbr1_el1 = val; emu_tlb_flush(); return 0;
    case SYS_KEY(3,0,2,0,2):  e->st.tcr_el1 = val; emu_tlb_flush(); return 0;
    case SYS_KEY(3,0,4,0,0):  e->st.spsr_el1 = val; return 0;
    case SYS_KEY(3,0,4,0,1):  e->st.elr_el1 = val; return 0;
    case SYS_KEY(3,0,4,1,0):  if ((e->st.pstate & 1u) == 0u) return -1; e->st.sp_el0 = val; return 0;
    case SYS_KEY(3,0,4,2,0):  e->st.pstate = (e->st.pstate & ~1u) | ((uint32_t)val & 1u); return 0;
    case SYS_KEY(3,0,5,2,0):  e->st.esr_el1 = val; return 0;
    case SYS_KEY(3,0,6,0,0):  e->st.far_el1 = val; return 0;
    case SYS_KEY(3,0,7,4,0):  e->par_el1 = val; return 0;
    case SYS_KEY(3,0,10,2,0): e->st.mair_el1 = val; emu_tlb_flush(); return 0;
    case SYS_KEY(3,0,12,0,0): e->st.vbar_el1 = val; return 0;
    case SYS_KEY(3,0,13,0,1): e->contextidr_el1 = val; return 0;
    case SYS_KEY(3,3,13,0,3): e->st.tpidrro_el0 = val; return 0;
    case SYS_KEY(3,0,13,0,4): e->st.tpidr_el1 = val; return 0;
    case SYS_KEY(3,0,14,1,0): e->cntkctl_el1 = val; return 0;
    default: return -1;
    }
}

int emu_exec_sys(one_emu_t *e, uint64_t pc, uint32_t insn, uint64_t *next_pc) {
    /* ERET */
    if (insn == 0xD69F03E0u) {
        if (((e->st.pstate >> 2) & 3u) < 1u) {
            emu_take_exception(e, 0x00u, 0, pc, 0, 0);
            return 0;
        }
        e->st.pstate = (uint32_t)e->st.spsr_el1;
        *next_pc = e->st.elr_el1;
        return 0;
    }

    /* MSR (immediate): SPSel / DAIFSet / DAIFClr */
    if ((insn & 0xFFF8F01Fu) == 0xD500401Fu) {
        unsigned op1 = (insn >> 16) & 7u;
        unsigned crm = (insn >> 8) & 15u;
        unsigned op2 = (insn >> 5) & 7u;
        if (((e->st.pstate >> 2) & 3u) < 1u) {
            emu_take_exception(e, 0x00u, 0, pc, 0, 0);
            return 0;
        }
        if (op1 == 0 && op2 == 5) {
            e->st.pstate = (e->st.pstate & ~1u) | (crm & 1u);
            return 0;
        }
        if (op1 == 3 && op2 == 6) { /* DAIFSet */
            e->st.pstate |= (crm & 15u) << 6;
            return 0;
        }
        if (op1 == 3 && op2 == 7) { /* DAIFClr */
            e->st.pstate &= ~((crm & 15u) << 6);
            return 0;
        }
        emu_take_exception(e, 0x00u, 0, pc, 0, 0);
        return 0;
    }

    /* MRS / MSR (register) */
    if ((insn & 0xFFD00000u) == 0xD5100000u) {
        int is_read = (int)((insn >> 21) & 1u);
        unsigned op0 = ((insn >> 19) & 1u) + 2u;
        unsigned op1 = (insn >> 16) & 7u;
        unsigned crn = (insn >> 12) & 15u;
        unsigned crm = (insn >> 8) & 15u;
        unsigned op2 = (insn >> 5) & 7u;
        unsigned rt = insn & 31u;
        uint32_t key = SYS_KEY(op0, op1, crn, crm, op2);

        if (is_read) {
            uint64_t val = 0;
            if (sysreg_read(e, key, &val) != 0) {
                emu_take_exception(e, 0x00u, 0, pc, 0, 0);
                return 0;
            }
            if (rt != 31) e->st.x[rt] = val;
        } else {
            uint64_t val = (rt == 31) ? 0ULL : e->st.x[rt];
            if (sysreg_write(e, key, val) != 0) {
                emu_take_exception(e, 0x00u, 0, pc, 0, 0);
                return 0;
            }
        }
        return 0;
    }

    /* SYS (TLBI/IC/DC/AT) */
    if ((insn & 0xFFD80000u) == 0xD5080000u) {
        unsigned op1 = (insn >> 16) & 7u;
        unsigned crn = (insn >> 12) & 15u;
        unsigned crm = (insn >> 8) & 15u;
        unsigned op2 = (insn >> 5) & 7u;
        unsigned rt = insn & 31u;
        /* TLBI (CRn=8) */
        if (crn == 8u) {
            emu_tlb_flush();
            return 0;
        }
        /* AT S1E1R/W, S1E0R/W (CRn=7, CRm=8) */
        if (crn == 7u && crm == 8u) {
            uint64_t va = (rt == 31) ? 0ULL : e->st.x[rt];
            int acc = (op2 & 1u) ? 1 : 0;
            unsigned el = (op1 == 0u && op2 < 2u) ? 1u : 0u;
            uint64_t pa = 0;
            uint32_t fsc = 0;
            uint8_t attr = 0;
            if (emu_mmu_translate_attr(e, va, acc, el, &pa, &fsc, &attr) == 0) {
                e->par_el1 = ((uint64_t)attr << 56) | (pa & 0x0000FFFFFFFFF000ULL);
            } else {
                e->par_el1 = ((uint64_t)fsc << 1) | 1ULL;
            }
        }
        return 0;
    }

    /* WFI hint */
    if (insn == 0xD503207Fu) {
        e->in_wfi = 1;
        return 0;
    }

    /* Undefined instruction -> take sync exception */
    emu_take_exception(e, 0x00u, 0, pc, 0, 0);
    return 0;
}
