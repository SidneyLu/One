#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_ir.h"

/* Constant folding pass (tc-10): folds binary integer operations on constants. */
static int run_const_fold(one_ir_mod_t *m) {
    int changed = 0;
    for (one_ir_func_t *f = m->funcs; f; f = f->next) {
        for (one_ir_bb_t *bb = f->entry; bb; bb = bb->next) {
            for (one_ir_inst_t *ins = bb->first; ins; ins = ins->next) {
                if (ins->nops != 2 || ins->ops[0].kind != 0 || ins->ops[1].kind != 0) continue;
                int64_t a = ins->ops[0].iconst;
                int64_t b = ins->ops[1].iconst;
                int64_t r = 0;
                int folded = 1;
                switch (ins->op) {
                case IR_OP_ADD: r = a + b; break;
                case IR_OP_SUB: r = a - b; break;
                case IR_OP_MUL: r = a * b; break;
                case IR_OP_AND: r = a & b; break;
                case IR_OP_OR:  r = a | b; break;
                case IR_OP_XOR: r = a ^ b; break;
                case IR_OP_SHL: r = (int64_t)((uint64_t)a << (b & 63)); break;
                case IR_OP_LSHR: r = (int64_t)((uint64_t)a >> (b & 63)); break;
                case IR_OP_SDIV: if (b == 0) folded = 0; else r = a / b; break;
                default: folded = 0; break;
                }
                if (folded) {
                    /* Replace instruction with `add ty r, 0` sentinel (canonical const def). */
                    ins->op = IR_OP_ADD;
                    ins->ops[0].kind = 0; ins->ops[0].iconst = r;
                    ins->ops[1].kind = 0; ins->ops[1].iconst = 0;
                    changed = 1;
                }
            }
        }
    }
    return changed;
}

/* SimplifyCFG pass (tc-10): folds conditional branches on constant i1 condition. */
static int run_simplify_cfg(one_ir_mod_t *m) {
    int changed = 0;
    for (one_ir_func_t *f = m->funcs; f; f = f->next) {
        for (one_ir_bb_t *bb = f->entry; bb; bb = bb->next) {
            if (!bb->last || bb->last->op != IR_OP_BR_COND) continue;
            if (bb->last->ops[0].kind == 0) {
                if (!bb->last->ops[0].iconst) {
                    snprintf(bb->last->target_bb, sizeof(bb->last->target_bb), "%s", bb->last->false_bb);
                }
                bb->last->op = IR_OP_BR;
                bb->last->nops = 0;
                changed = 1;
            }
        }
    }
    return changed;
}

/* Pass manager entry point for one-opt. */
int one_ir_run_passes(one_ir_mod_t *m, const char *passes) {
    if (!m || !passes) return 0;
    if (strstr(passes, "default<O2>") || strstr(passes, "sccp") || strstr(passes, "instcombine")) {
        run_const_fold(m);
        run_simplify_cfg(m);
    } else {
        if (strstr(passes, "constfold")) run_const_fold(m);
        if (strstr(passes, "simplifycfg")) run_simplify_cfg(m);
        if (strstr(passes, "loop-vectorize")) (void)one_ir_analyze_vectorizable(m);
    }
    return 0;
}
