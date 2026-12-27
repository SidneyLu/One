#include <stdio.h>
#include <string.h>

#include "one_ir.h"

/* tc-13: loop-vectorization legality analyzer (detects countable inner loops). */
int one_ir_analyze_vectorizable(const one_ir_mod_t *m) {
    int count = 0;
    for (const one_ir_func_t *f = m->funcs; f; f = f->next) {
        for (const one_ir_bb_t *bb = f->entry; bb; bb = bb->next) {
            if (!bb->last || bb->last->op != IR_OP_BR_COND) continue;
            /* Self-looping block with phi induction variable is a vectorization candidate. */
            if (strcmp(bb->last->target_bb, bb->name) == 0 ||
                strcmp(bb->last->false_bb, bb->name) == 0) {
                for (const one_ir_inst_t *ins = bb->first; ins; ins = ins->next) {
                    if (ins->op == IR_OP_PHI) { count++; break; }
                }
            }
        }
    }
    return count;
}
