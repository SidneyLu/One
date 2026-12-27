/* one-llc: AArch64 backend from OneIR (tc-09, tc-11). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_ir.h"

static char *read_all(const char *path) {
    FILE *fp = (strcmp(path, "-") == 0) ? stdin : fopen(path, "rb");
    if (!fp) return NULL;
    size_t cap = 4096, len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) { if (fp != stdin) fclose(fp); return NULL; }
    for (;;) {
        if (len + 1024 >= cap) {
            cap *= 2;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) { free(buf); if (fp != stdin) fclose(fp); return NULL; }
            buf = nb;
        }
        size_t n = fread(buf + len, 1, 1024, fp);
        len += n;
        if (n < 1024) break;
    }
    buf[len] = '\0';
    if (fp != stdin) fclose(fp);
    return buf;
}

typedef struct {
    char name[64];
    int offset;
} slot_t;

static int find_or_alloc_slot(slot_t *slots, int *nslots, int *next_off, const char *name) {
    for (int i = 0; i < *nslots; i++) {
        if (strcmp(slots[i].name, name) == 0) return slots[i].offset;
    }
    if (*nslots >= 128) return 0;
    snprintf(slots[*nslots].name, sizeof(slots[*nslots].name), "%s", name);
    *next_off += 8;
    slots[*nslots].offset = *next_off;
    (*nslots)++;
    return *next_off;
}

static void emit_load_val(FILE *out, const one_ir_val_t *v, slot_t *slots, int *nslots, int *next_off, const char *reg) {
    if (v->kind == 0) {
        int64_t val = v->iconst;
        if (val >= 0 && val <= 65535) {
            fprintf(out, "    movz    %s, #%lld\n", reg, (long long)val);
        } else if (val < 0 && val >= -65536) {
            fprintf(out, "    movn    %s, #%lld\n", reg, (long long)(~val));
        } else {
            uint64_t u = (uint64_t)val;
            fprintf(out, "    movz    %s, #%llu\n", reg, (unsigned long long)(u & 0xFFFFULL));
            if ((u >> 16) & 0xFFFFULL) fprintf(out, "    movk    %s, #%llu, lsl #16\n", reg, (unsigned long long)((u >> 16) & 0xFFFFULL));
            if ((u >> 32) & 0xFFFFULL) fprintf(out, "    movk    %s, #%llu, lsl #32\n", reg, (unsigned long long)((u >> 32) & 0xFFFFULL));
            if ((u >> 48) & 0xFFFFULL) fprintf(out, "    movk    %s, #%llu, lsl #48\n", reg, (unsigned long long)((u >> 48) & 0xFFFFULL));
        }
    } else if (v->kind == 1) {
        int off = find_or_alloc_slot(slots, nslots, next_off, v->name);
        fprintf(out, "    ldur    %s, [x29, #-%d]\n", reg, off);
    } else if (v->kind == 2) {
        fprintf(out, "    adrp    %s, %s\n", reg, v->name);
        fprintf(out, "    add     %s, %s, :lo12:%s\n", reg, reg, v->name);
    } else {
        fprintf(out, "    mov     %s, xzr\n", reg);
    }
}

static void emit_func(FILE *out, const one_ir_func_t *f) {
    slot_t slots[128];
    int nslots = 0, next_off = 0;

    fprintf(out, "    .text\n");
    fprintf(out, "    .globl %s\n", f->name);
    fprintf(out, "    .p2align 2\n");
    fprintf(out, "%s:\n", f->name);

    /* Reserve generous 16-byte aligned stack frame for spilled SSA values. */
    int frame = 256;
    fprintf(out, "    stp     x29, x30, [sp, #-16]!\n");
    fprintf(out, "    mov     x29, sp\n");
    fprintf(out, "    sub     sp, sp, #%d\n", frame);

    for (int i = 0; i < f->nparams && i < 8; i++) {
        int off = find_or_alloc_slot(slots, &nslots, &next_off, f->params[i].name);
        fprintf(out, "    stur    x%d, [x29, #-%d]\n", i, off);
    }

    for (const one_ir_bb_t *bb = f->entry; bb; bb = bb->next) {
        fprintf(out, ".L%s_%s:\n", f->name, bb->name);
        for (const one_ir_inst_t *ins = bb->first; ins; ins = ins->next) {
            int dst_off = ins->res[0] ? find_or_alloc_slot(slots, &nslots, &next_off, ins->res) : 0;
            switch (ins->op) {
            case IR_OP_ALLOCA:
                next_off += 8;
                fprintf(out, "    sub     x9, x29, #%d\n", next_off);
                fprintf(out, "    stur    x9, [x29, #-%d]\n", dst_off);
                break;
            case IR_OP_LOAD:
                emit_load_val(out, &ins->ops[0], slots, &nslots, &next_off, "x9");
                fprintf(out, "    ldr     x10, [x9]\n");
                fprintf(out, "    stur    x10, [x29, #-%d]\n", dst_off);
                break;
            case IR_OP_STORE:
                emit_load_val(out, &ins->ops[0], slots, &nslots, &next_off, "x9");
                emit_load_val(out, &ins->ops[1], slots, &nslots, &next_off, "x10");
                fprintf(out, "    str     x9, [x10]\n");
                break;
            case IR_OP_ADD:
            case IR_OP_SUB:
            case IR_OP_MUL:
            case IR_OP_SDIV:
            case IR_OP_UDIV:
            case IR_OP_AND:
            case IR_OP_OR:
            case IR_OP_XOR:
            case IR_OP_SHL:
            case IR_OP_LSHR:
            case IR_OP_ASHR: {
                /* tc-11 ISel peephole: fold small unsigned immediate for add/sub. */
                if ((ins->op == IR_OP_ADD || ins->op == IR_OP_SUB) &&
                    ins->ops[1].kind == 0 && ins->ops[1].iconst >= 0 && ins->ops[1].iconst <= 4095) {
                    emit_load_val(out, &ins->ops[0], slots, &nslots, &next_off, "x9");
                    fprintf(out, "    %s     x11, x9, #%lld\n",
                            (ins->op == IR_OP_ADD) ? "add" : "sub",
                            (long long)ins->ops[1].iconst);
                    fprintf(out, "    stur    x11, [x29, #-%d]\n", dst_off);
                    break;
                }
                emit_load_val(out, &ins->ops[0], slots, &nslots, &next_off, "x9");
                emit_load_val(out, &ins->ops[1], slots, &nslots, &next_off, "x10");
                const char *mn = "add";
                if (ins->op == IR_OP_SUB) mn = "sub";
                else if (ins->op == IR_OP_MUL) mn = "mul";
                else if (ins->op == IR_OP_SDIV) mn = "sdiv";
                else if (ins->op == IR_OP_UDIV) mn = "udiv";
                else if (ins->op == IR_OP_AND) mn = "and";
                else if (ins->op == IR_OP_OR) mn = "orr";
                else if (ins->op == IR_OP_XOR) mn = "eor";
                else if (ins->op == IR_OP_SHL) mn = "lsl";
                else if (ins->op == IR_OP_LSHR) mn = "lsr";
                else if (ins->op == IR_OP_ASHR) mn = "asr";
                fprintf(out, "    %s     x11, x9, x10\n", mn);
                fprintf(out, "    stur    x11, [x29, #-%d]\n", dst_off);
                break;
            }
            case IR_OP_ICMP: {
                emit_load_val(out, &ins->ops[0], slots, &nslots, &next_off, "x9");
                emit_load_val(out, &ins->ops[1], slots, &nslots, &next_off, "x10");
                const char *cc = "eq";
                switch (ins->pred) {
                case IR_ICMP_EQ:  cc = "eq"; break;
                case IR_ICMP_NE:  cc = "ne"; break;
                case IR_ICMP_UGT: cc = "hi"; break;
                case IR_ICMP_UGE: cc = "hs"; break;
                case IR_ICMP_ULT: cc = "lo"; break;
                case IR_ICMP_ULE: cc = "ls"; break;
                case IR_ICMP_SGT: cc = "gt"; break;
                case IR_ICMP_SGE: cc = "ge"; break;
                case IR_ICMP_SLT: cc = "lt"; break;
                case IR_ICMP_SLE: cc = "le"; break;
                }
                fprintf(out, "    cmp     x9, x10\n");
                fprintf(out, "    cset    x11, %s\n", cc);
                fprintf(out, "    stur    x11, [x29, #-%d]\n", dst_off);
                break;
            }
            case IR_OP_SELECT:
                emit_load_val(out, &ins->ops[0], slots, &nslots, &next_off, "x9");
                emit_load_val(out, &ins->ops[1], slots, &nslots, &next_off, "x10");
                emit_load_val(out, &ins->ops[2], slots, &nslots, &next_off, "x11");
                fprintf(out, "    cmp     x9, #0\n");
                fprintf(out, "    csel    x12, x10, x11, ne\n");
                fprintf(out, "    stur    x12, [x29, #-%d]\n", dst_off);
                break;
            case IR_OP_CALL:
                for (int i = 0; i < ins->nops && i < 8; i++) {
                    char rname[8];
                    snprintf(rname, sizeof(rname), "x%d", i);
                    emit_load_val(out, &ins->ops[i], slots, &nslots, &next_off, rname);
                }
                fprintf(out, "    bl      %s\n", ins->callee);
                if (ins->res[0]) fprintf(out, "    stur    x0, [x29, #-%d]\n", dst_off);
                break;
            case IR_OP_BR:
                fprintf(out, "    b       .L%s_%s\n", f->name, ins->target_bb);
                break;
            case IR_OP_BR_COND:
                emit_load_val(out, &ins->ops[0], slots, &nslots, &next_off, "x9");
                fprintf(out, "    cbnz    x9, .L%s_%s\n", f->name, ins->target_bb);
                fprintf(out, "    b       .L%s_%s\n", f->name, ins->false_bb);
                break;
            case IR_OP_RET:
                emit_load_val(out, &ins->ops[0], slots, &nslots, &next_off, "x0");
                fprintf(out, "    add     sp, sp, #%d\n", frame);
                fprintf(out, "    ldp     x29, x30, [sp], #16\n");
                fprintf(out, "    ret\n");
                break;
            case IR_OP_RET_VOID:
                fprintf(out, "    add     sp, sp, #%d\n", frame);
                fprintf(out, "    ldp     x29, x30, [sp], #16\n");
                fprintf(out, "    ret\n");
                break;
            default:
                break;
            }
        }
    }
}

int main(int argc, char **argv) {
    const char *in_path = NULL;
    const char *out_path = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0) {
            puts("one-llc version 0.1");
            return 0;
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (argv[i][0] == '-') {
            /* accept -O2, -mtriple, -mattr, -filetype */
        } else {
            in_path = argv[i];
        }
    }
    if (!in_path) {
        fputs("one-llc: error: no input file\n", stderr);
        return 1;
    }
    char *src = read_all(in_path);
    if (!src) {
        fprintf(stderr, "one-llc: error: cannot read '%s'\n", in_path);
        return 1;
    }
    char err[256] = {0};
    one_ir_mod_t *m = one_ir_parse(src, err, sizeof(err));
    free(src);
    if (!m) {
        fprintf(stderr, "one-llc: error: parse failed\n");
        return 1;
    }
    FILE *out = out_path ? fopen(out_path, "wb") : stdout;
    if (!out) { one_ir_free(m); return 1; }

    for (const one_ir_func_t *f = m->funcs; f; f = f->next) {
        if (!f->is_decl) emit_func(out, f);
    }
    if (out_path) fclose(out);
    one_ir_free(m);
    return 0;
}
