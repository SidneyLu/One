#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_ir.h"

/* ---------------- Type helpers ---------------- */

typedef struct type_node {
    one_ir_type_t ty;
    struct type_node *next;
} type_node_t;

static one_ir_type_t *alloc_type(one_ir_mod_t *m, one_ir_ty_kind_t k, unsigned bits, uint64_t len, one_ir_type_t *elem) {
    for (type_node_t *n = (type_node_t *)m->types; n; n = n->next) {
        if (n->ty.kind == k && n->ty.bits == bits && n->ty.array_len == len && n->ty.elem == elem) {
            return &n->ty;
        }
    }
    type_node_t *n = (type_node_t *)calloc(1, sizeof(*n));
    if (!n) return NULL;
    n->ty.kind = k;
    n->ty.bits = bits;
    n->ty.array_len = len;
    n->ty.elem = elem;
    n->next = (type_node_t *)m->types;
    m->types = &n->ty;
    return &n->ty;
}

uint64_t one_ir_type_size(const one_ir_type_t *t) {
    if (!t) return 0;
    switch (t->kind) {
    case IR_TY_VOID: return 0;
    case IR_TY_PTR:  return 8;
    case IR_TY_INT:  return (t->bits + 7u) / 8u;
    case IR_TY_FLOAT: return 4;
    case IR_TY_DOUBLE: return 8;
    case IR_TY_VEC: return t->array_len * one_ir_type_size(t->elem);
    case IR_TY_ARRAY: return t->array_len * one_ir_type_size(t->elem);
    }
    return 0;
}

static void fmt_type(const one_ir_type_t *t, char *buf, size_t n) {
    if (!t) { snprintf(buf, n, "void"); return; }
    switch (t->kind) {
    case IR_TY_VOID: snprintf(buf, n, "void"); break;
    case IR_TY_PTR:  snprintf(buf, n, "ptr"); break;
    case IR_TY_INT:  snprintf(buf, n, "i%u", t->bits); break;
    case IR_TY_FLOAT: snprintf(buf, n, "float"); break;
    case IR_TY_DOUBLE: snprintf(buf, n, "double"); break;
    case IR_TY_VEC: {
        char inner[32];
        fmt_type(t->elem, inner, sizeof(inner));
        snprintf(buf, n, "<%llu x %.20s>", (unsigned long long)t->array_len, inner);
        break;
    }
    case IR_TY_ARRAY: {
        char inner[32];
        fmt_type(t->elem, inner, sizeof(inner));
        snprintf(buf, n, "[%llu x %.24s]", (unsigned long long)t->array_len, inner);
        break;
    }
    }
}

/* ---------------- Parser ---------------- */

typedef struct {
    const char *p;
    one_ir_mod_t *m;
    char *err;
    size_t errlen;
    int next_anon_val;
    int next_anon_bb;
} parser_t;

static void set_err(char *buf, size_t len, const char *fmt, ...) {
    if (!buf || len == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, len, fmt, ap);
    va_end(ap);
}

static void skip_ws(parser_t *ps) {
    for (;;) {
        while (*ps->p && (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\r' || *ps->p == '\n')) ps->p++;
        if (*ps->p == ';') {
            while (*ps->p && *ps->p != '\n') ps->p++;
            continue;
        }
        break;
    }
}

static void skip_line(parser_t *ps) {
    while (*ps->p && *ps->p != '\n') ps->p++;
    if (*ps->p == '\n') ps->p++;
}

static int is_ident_char(char c) {
    return isalnum((unsigned char)c) || c == '_' || c == '.' || c == '-' || c == '$';
}

static int parse_word(parser_t *ps, char *out, size_t n) {
    skip_ws(ps);
    size_t i = 0;
    while (is_ident_char(*ps->p)) {
        if (i + 1 < n) out[i++] = *ps->p;
        ps->p++;
    }
    out[i] = '\0';
    return i > 0;
}

static int peek_word(parser_t *ps, const char *w) {
    const char *save = ps->p;
    char buf[64];
    int ok = parse_word(ps, buf, sizeof(buf)) && strcmp(buf, w) == 0;
    ps->p = save;
    return ok;
}

static int match_char(parser_t *ps, char c) {
    skip_ws(ps);
    if (*ps->p == c) { ps->p++; return 1; }
    return 0;
}

static int parse_name(parser_t *ps, char prefix, char *out, size_t n) {
    skip_ws(ps);
    if (*ps->p != prefix) return 0;
    ps->p++;
    size_t i = 0;
    if (*ps->p == '"') {
        ps->p++;
        while (*ps->p && *ps->p != '"') {
            if (i + 1 < n) out[i++] = *ps->p;
            ps->p++;
        }
        if (*ps->p == '"') ps->p++;
    } else {
        while (is_ident_char(*ps->p)) {
            if (i + 1 < n) out[i++] = *ps->p;
            ps->p++;
        }
    }
    out[i] = '\0';
    return i > 0;
}

static int is_attr_word(const char *w) {
    return strcmp(w, "dso_local") == 0 || strcmp(w, "noundef") == 0 ||
           strcmp(w, "signext") == 0 || strcmp(w, "zeroext") == 0 ||
           strcmp(w, "nonnull") == 0 || strcmp(w, "readonly") == 0 ||
           strcmp(w, "writeonly") == 0 || strcmp(w, "nocapture") == 0 ||
           strcmp(w, "nofree") == 0 || strcmp(w, "internal") == 0 ||
           strcmp(w, "private") == 0 || strcmp(w, "unnamed_addr") == 0 ||
           strcmp(w, "local_unnamed_addr") == 0 || strcmp(w, "external") == 0 ||
           strcmp(w, "common") == 0 || strcmp(w, "linkonce_odr") == 0 ||
           strcmp(w, "weak") == 0 || strcmp(w, "nsw") == 0 ||
           strcmp(w, "nuw") == 0 || strcmp(w, "exact") == 0 ||
           strcmp(w, "inbounds") == 0;
}

static void skip_attrs(parser_t *ps) {
    for (;;) {
        const char *save = ps->p;
        skip_ws(ps);
        if (*ps->p == '#') {
            ps->p++;
            while (isdigit((unsigned char)*ps->p)) ps->p++;
            continue;
        }
        char w[64];
        if (parse_word(ps, w, sizeof(w)) && is_attr_word(w)) continue;
        ps->p = save;
        break;
    }
}

static one_ir_type_t *parse_type(parser_t *ps) {
    skip_ws(ps);
    if (*ps->p == '[') {
        ps->p++;
        char num[32];
        size_t i = 0;
        while (isdigit((unsigned char)*ps->p) && i + 1 < sizeof(num)) num[i++] = *ps->p++;
        num[i] = '\0';
        uint64_t len = strtoull(num, NULL, 10);
        char xw[8];
        parse_word(ps, xw, sizeof(xw));
        one_ir_type_t *elem = parse_type(ps);
        match_char(ps, ']');
        return alloc_type(ps->m, IR_TY_ARRAY, 0, len, elem);
    }
    char w[64];
    if (!parse_word(ps, w, sizeof(w))) return NULL;
    if (strcmp(w, "void") == 0) return alloc_type(ps->m, IR_TY_VOID, 0, 0, NULL);
    if (strcmp(w, "float") == 0) return alloc_type(ps->m, IR_TY_FLOAT, 32, 0, NULL);
    if (strcmp(w, "double") == 0) return alloc_type(ps->m, IR_TY_DOUBLE, 64, 0, NULL);
    if (strcmp(w, "ptr") == 0) return alloc_type(ps->m, IR_TY_PTR, 64, 0, NULL);
    if (w[0] == 'i' && isdigit((unsigned char)w[1])) {
        unsigned bits = (unsigned)strtoul(w + 1, NULL, 10);
        return alloc_type(ps->m, IR_TY_INT, bits, 0, NULL);
    }
    if (strcmp(w, "label") == 0) return alloc_type(ps->m, IR_TY_PTR, 64, 0, NULL);
    return NULL;
}

static void skip_comma_align_meta(parser_t *ps) {
    for (;;) {
        while (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\r') ps->p++;
        if (*ps->p != ',') break;
        ps->p++;
        while (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\r') ps->p++;
        if (*ps->p == '!') {
            while (*ps->p && *ps->p != '\n' && *ps->p != ',') ps->p++;
            continue;
        }
        if (strncmp(ps->p, "align", 5) == 0 && (ps->p[5] == ' ' || ps->p[5] == '\t')) {
            ps->p += 5;
            while (*ps->p == ' ' || *ps->p == '\t') ps->p++;
            while (isdigit((unsigned char)*ps->p)) ps->p++;
            continue;
        }
        break;
    }
}

static int parse_val(parser_t *ps, one_ir_type_t *ty, one_ir_val_t *out) {
    memset(out, 0, sizeof(*out));
    out->ty = ty;
    skip_attrs(ps);
    skip_ws(ps);
    if (*ps->p == '%') {
        out->kind = 1;
        return parse_name(ps, '%', out->name, sizeof(out->name));
    }
    if (*ps->p == '@') {
        out->kind = 2;
        return parse_name(ps, '@', out->name, sizeof(out->name));
    }
    char w[64];
    if (!parse_word(ps, w, sizeof(w))) return 0;
    if (strcmp(w, "true") == 0) { out->kind = 0; out->iconst = 1; return 1; }
    if (strcmp(w, "false") == 0) { out->kind = 0; out->iconst = 0; return 1; }
    if (strcmp(w, "null") == 0 || strcmp(w, "zeroinitializer") == 0) { out->kind = 0; out->iconst = 0; return 1; }
    if (strcmp(w, "undef") == 0 || strcmp(w, "poison") == 0) { out->kind = 3; out->iconst = 0; return 1; }
    if (isdigit((unsigned char)w[0]) || w[0] == '-') {
        out->kind = 0;
        out->iconst = strtoll(w, NULL, 10);
        return 1;
    }
    return 0;
}

static int parse_icmp_pred(const char *w, one_ir_icmp_t *out) {
    if (strcmp(w, "eq") == 0)  { *out = IR_ICMP_EQ; return 1; }
    if (strcmp(w, "ne") == 0)  { *out = IR_ICMP_NE; return 1; }
    if (strcmp(w, "ugt") == 0) { *out = IR_ICMP_UGT; return 1; }
    if (strcmp(w, "uge") == 0) { *out = IR_ICMP_UGE; return 1; }
    if (strcmp(w, "ult") == 0) { *out = IR_ICMP_ULT; return 1; }
    if (strcmp(w, "ule") == 0) { *out = IR_ICMP_ULE; return 1; }
    if (strcmp(w, "sgt") == 0) { *out = IR_ICMP_SGT; return 1; }
    if (strcmp(w, "sge") == 0) { *out = IR_ICMP_SGE; return 1; }
    if (strcmp(w, "slt") == 0) { *out = IR_ICMP_SLT; return 1; }
    if (strcmp(w, "sle") == 0) { *out = IR_ICMP_SLE; return 1; }
    return 0;
}

static one_ir_bb_t *append_bb(one_ir_func_t *f, const char *name) {
    one_ir_bb_t *bb = (one_ir_bb_t *)calloc(1, sizeof(*bb));
    if (!bb) return NULL;
    snprintf(bb->name, sizeof(bb->name), "%s", name);
    if (!f->entry) { f->entry = f->last_bb = bb; }
    else { f->last_bb->next = bb; f->last_bb = bb; }
    return bb;
}

static void append_inst(one_ir_bb_t *bb, one_ir_inst_t *ins) {
    if (!bb->first) { bb->first = bb->last = ins; }
    else { bb->last->next = ins; bb->last = ins; }
}

static int parse_cstring(parser_t *ps, uint8_t **out_data, size_t *out_len) {
    skip_ws(ps);
    if (ps->p[0] != 'c' || ps->p[1] != '"') return 0;
    ps->p += 2;
    size_t cap = 64, len = 0;
    uint8_t *buf = (uint8_t *)malloc(cap);
    if (!buf) return 0;
    while (*ps->p && *ps->p != '"') {
        uint8_t b = 0;
        if (*ps->p == '\\' && isxdigit((unsigned char)ps->p[1]) && isxdigit((unsigned char)ps->p[2])) {
            char hx[3] = { ps->p[1], ps->p[2], '\0' };
            b = (uint8_t)strtoul(hx, NULL, 16);
            ps->p += 3;
        } else {
            b = (uint8_t)*ps->p++;
        }
        if (len + 1 >= cap) {
            cap *= 2;
            uint8_t *nb = (uint8_t *)realloc(buf, cap);
            if (!nb) { free(buf); return 0; }
            buf = nb;
        }
        buf[len++] = b;
    }
    if (*ps->p == '"') ps->p++;
    *out_data = buf;
    *out_len = len;
    return 1;
}

static int parse_global(parser_t *ps) {
    one_ir_global_t *g = (one_ir_global_t *)calloc(1, sizeof(*g));
    if (!g) return -1;
    if (!parse_name(ps, '@', g->name, sizeof(g->name))) { free(g); return -1; }
    if (!match_char(ps, '=')) { free(g); skip_line(ps); return 0; }
    skip_attrs(ps);
    char kw[32];
    if (parse_word(ps, kw, sizeof(kw))) {
        if (strcmp(kw, "constant") == 0) g->is_const = 1;
        else if (strcmp(kw, "global") == 0) g->is_const = 0;
    }
    g->ty = parse_type(ps);
    size_t sz = (size_t)one_ir_type_size(g->ty);
    if (sz == 0) sz = 8;

    skip_ws(ps);
    if (ps->p[0] == 'c' && ps->p[1] == '"') {
        uint8_t *str = NULL;
        size_t slen = 0;
        if (parse_cstring(ps, &str, &slen)) {
            g->data = str;
            g->data_len = slen;
        }
    } else if (ps->p[0] == '[') {
        /* Simple integer array initializer */
        g->data = (uint8_t *)calloc(1, sz);
        g->data_len = sz;
        ps->p++;
        size_t off = 0;
        size_t esz = (g->ty && g->ty->elem) ? (size_t)one_ir_type_size(g->ty->elem) : 4;
        while (*ps->p && *ps->p != ']') {
            one_ir_type_t *et = parse_type(ps);
            one_ir_val_t v;
            if (parse_val(ps, et, &v) && off + esz <= sz) {
                memcpy(g->data + off, &v.iconst, esz <= 8 ? esz : 8);
                off += esz;
            }
            if (!match_char(ps, ',')) break;
        }
        match_char(ps, ']');
    } else {
        g->data = (uint8_t *)calloc(1, sz);
        g->data_len = sz;
        one_ir_val_t v;
        if (parse_val(ps, g->ty, &v) && v.kind == 0) {
            memcpy(g->data, &v.iconst, sz <= 8 ? sz : 8);
        }
    }
    skip_line(ps);
    g->next = ps->m->globals;
    ps->m->globals = g;
    return 0;
}

static int parse_inst(parser_t *ps, one_ir_func_t *f, one_ir_bb_t *bb) {
    skip_ws(ps);
    if (*ps->p == '}' || *ps->p == '\0') return 0;

    one_ir_inst_t *ins = (one_ir_inst_t *)calloc(1, sizeof(*ins));
    if (!ins) return -1;

    /* Check optional `%res =` */
    if (*ps->p == '%') {
        const char *save = ps->p;
        char rname[64];
        if (parse_name(ps, '%', rname, sizeof(rname)) && match_char(ps, '=')) {
            snprintf(ins->res, sizeof(ins->res), "%s", rname);
        } else {
            ps->p = save;
        }
    }

    char opw[64];
    if (!parse_word(ps, opw, sizeof(opw))) { free(ins); skip_line(ps); return 1; }

    if (strcmp(opw, "ret") == 0) {
        if (peek_word(ps, "void")) {
            parse_word(ps, opw, sizeof(opw));
            ins->op = IR_OP_RET_VOID;
            ins->ty = alloc_type(ps->m, IR_TY_VOID, 0, 0, NULL);
        } else {
            ins->op = IR_OP_RET;
            ins->ty = parse_type(ps);
            parse_val(ps, ins->ty, &ins->ops[0]);
            ins->nops = 1;
        }
    } else if (strcmp(opw, "unreachable") == 0) {
        ins->op = IR_OP_UNREACHABLE;
    } else if (strcmp(opw, "br") == 0) {
        if (peek_word(ps, "label")) {
            parse_word(ps, opw, sizeof(opw));
            ins->op = IR_OP_BR;
            parse_name(ps, '%', ins->target_bb, sizeof(ins->target_bb));
        } else {
            ins->op = IR_OP_BR_COND;
            one_ir_type_t *ct = parse_type(ps);
            parse_val(ps, ct, &ins->ops[0]);
            ins->nops = 1;
            match_char(ps, ',');
            parse_word(ps, opw, sizeof(opw)); /* label */
            parse_name(ps, '%', ins->target_bb, sizeof(ins->target_bb));
            match_char(ps, ',');
            parse_word(ps, opw, sizeof(opw)); /* label */
            parse_name(ps, '%', ins->false_bb, sizeof(ins->false_bb));
        }
    } else if (strcmp(opw, "switch") == 0) {
        ins->op = IR_OP_SWITCH;
        ins->ty = parse_type(ps);
        parse_val(ps, ins->ty, &ins->ops[0]);
        ins->nops = 1;
        match_char(ps, ',');
        parse_word(ps, opw, sizeof(opw)); /* label */
        parse_name(ps, '%', ins->target_bb, sizeof(ins->target_bb));
        if (match_char(ps, '[')) {
            int cap = 8;
            ins->sw_cases = (one_ir_sw_case_t *)calloc((size_t)cap, sizeof(*ins->sw_cases));
            while (*ps->p && *ps->p != ']') {
                skip_ws(ps);
                if (*ps->p == ']') break;
                one_ir_type_t *ct = parse_type(ps);
                one_ir_val_t cv;
                parse_val(ps, ct, &cv);
                match_char(ps, ',');
                parse_word(ps, opw, sizeof(opw)); /* label */
                char cbb[64] = {0};
                parse_name(ps, '%', cbb, sizeof(cbb));
                if (ins->nsw >= cap) {
                    cap *= 2;
                    ins->sw_cases = (one_ir_sw_case_t *)realloc(ins->sw_cases, (size_t)cap * sizeof(*ins->sw_cases));
                }
                ins->sw_cases[ins->nsw].val = cv.iconst;
                snprintf(ins->sw_cases[ins->nsw].bb, sizeof(ins->sw_cases[ins->nsw].bb), "%s", cbb);
                ins->nsw++;
                skip_ws(ps);
            }
            match_char(ps, ']');
        }
    } else if (strcmp(opw, "alloca") == 0) {
        ins->op = IR_OP_ALLOCA;
        ins->aux_ty = parse_type(ps);
        ins->ty = alloc_type(ps->m, IR_TY_PTR, 64, 0, NULL);
    } else if (strcmp(opw, "load") == 0) {
        ins->op = IR_OP_LOAD;
        ins->ty = parse_type(ps);
        match_char(ps, ',');
        one_ir_type_t *pt = parse_type(ps);
        parse_val(ps, pt, &ins->ops[0]);
        ins->nops = 1;
    } else if (strcmp(opw, "store") == 0) {
        ins->op = IR_OP_STORE;
        one_ir_type_t *vt = parse_type(ps);
        ins->aux_ty = vt;
        parse_val(ps, vt, &ins->ops[0]);
        match_char(ps, ',');
        one_ir_type_t *pt = parse_type(ps);
        parse_val(ps, pt, &ins->ops[1]);
        ins->nops = 2;
    } else if (strcmp(opw, "getelementptr") == 0) {
        ins->op = IR_OP_GEP;
        skip_attrs(ps);
        ins->aux_ty = parse_type(ps);
        ins->ty = alloc_type(ps->m, IR_TY_PTR, 64, 0, NULL);
        match_char(ps, ',');
        one_ir_type_t *pt = parse_type(ps);
        parse_val(ps, pt, &ins->ops[0]);
        ins->nops = 1;
        while (match_char(ps, ',') && ins->nops < 8) {
            one_ir_type_t *it = parse_type(ps);
            if (!it) break;
            parse_val(ps, it, &ins->ops[ins->nops++]);
        }
    } else if (strcmp(opw, "phi") == 0) {
        ins->op = IR_OP_PHI;
        ins->ty = parse_type(ps);
        int cap = 4;
        ins->phi_in = (one_ir_phi_in_t *)calloc((size_t)cap, sizeof(*ins->phi_in));
        while (match_char(ps, '[')) {
            one_ir_val_t v;
            parse_val(ps, ins->ty, &v);
            match_char(ps, ',');
            char bbn[64] = {0};
            parse_name(ps, '%', bbn, sizeof(bbn));
            match_char(ps, ']');
            if (ins->nphi >= cap) {
                cap *= 2;
                ins->phi_in = (one_ir_phi_in_t *)realloc(ins->phi_in, (size_t)cap * sizeof(*ins->phi_in));
            }
            ins->phi_in[ins->nphi].val = v;
            snprintf(ins->phi_in[ins->nphi].bb, sizeof(ins->phi_in[ins->nphi].bb), "%s", bbn);
            ins->nphi++;
            if (!match_char(ps, ',')) break;
        }
    } else if (strcmp(opw, "icmp") == 0) {
        ins->op = IR_OP_ICMP;
        char pw[16];
        parse_word(ps, pw, sizeof(pw));
        parse_icmp_pred(pw, &ins->pred);
        ins->aux_ty = parse_type(ps);
        ins->ty = alloc_type(ps->m, IR_TY_INT, 1, 0, NULL);
        parse_val(ps, ins->aux_ty, &ins->ops[0]);
        match_char(ps, ',');
        parse_val(ps, ins->aux_ty, &ins->ops[1]);
        ins->nops = 2;
    } else if (strcmp(opw, "select") == 0) {
        ins->op = IR_OP_SELECT;
        one_ir_type_t *ct = parse_type(ps);
        parse_val(ps, ct, &ins->ops[0]);
        match_char(ps, ',');
        ins->ty = parse_type(ps);
        parse_val(ps, ins->ty, &ins->ops[1]);
        match_char(ps, ',');
        one_ir_type_t *t2 = parse_type(ps);
        parse_val(ps, t2, &ins->ops[2]);
        ins->nops = 3;
    } else if (strcmp(opw, "zext") == 0 || strcmp(opw, "sext") == 0 || strcmp(opw, "trunc") == 0 ||
               strcmp(opw, "ptrtoint") == 0 || strcmp(opw, "inttoptr") == 0 || strcmp(opw, "bitcast") == 0) {
        if (strcmp(opw, "zext") == 0) ins->op = IR_OP_ZEXT;
        else if (strcmp(opw, "sext") == 0) ins->op = IR_OP_SEXT;
        else if (strcmp(opw, "trunc") == 0) ins->op = IR_OP_TRUNC;
        else if (strcmp(opw, "ptrtoint") == 0) ins->op = IR_OP_PTRTOINT;
        else if (strcmp(opw, "inttoptr") == 0) ins->op = IR_OP_INTTOPTR;
        else ins->op = IR_OP_BITCAST;
        ins->aux_ty = parse_type(ps);
        parse_val(ps, ins->aux_ty, &ins->ops[0]);
        ins->nops = 1;
        char to_w[8];
        parse_word(ps, to_w, sizeof(to_w)); /* "to" */
        ins->ty = parse_type(ps);
    } else if (strcmp(opw, "call") == 0 || strcmp(opw, "tail") == 0) {
        if (strcmp(opw, "tail") == 0) parse_word(ps, opw, sizeof(opw));
        ins->op = IR_OP_CALL;
        skip_attrs(ps);
        ins->ty = parse_type(ps);
        /* Skip optional function signature `(ptr, ...)` */
        skip_ws(ps);
        if (*ps->p == '(') {
            int depth = 1;
            ps->p++;
            while (*ps->p && depth > 0) {
                if (*ps->p == '(') depth++;
                else if (*ps->p == ')') depth--;
                ps->p++;
            }
        }
        skip_ws(ps);
        if (*ps->p == '@') {
            parse_name(ps, '@', ins->callee, sizeof(ins->callee));
        } else if (*ps->p == '%') {
            ins->is_indirect_call = 1;
            parse_val(ps, alloc_type(ps->m, IR_TY_PTR, 64, 0, NULL), &ins->call_fn_val);
        }
        if (match_char(ps, '(')) {
            while (*ps->p && *ps->p != ')') {
                skip_ws(ps);
                if (*ps->p == ')') break;
                one_ir_type_t *at = parse_type(ps);
                if (!at) break;
                if (ins->nops < 8) {
                    parse_val(ps, at, &ins->ops[ins->nops++]);
                } else {
                    one_ir_val_t dummy;
                    parse_val(ps, at, &dummy);
                }
                if (!match_char(ps, ',')) break;
            }
            match_char(ps, ')');
        }
        if (ins->res[0] == '\0' && ins->ty && ins->ty->kind != IR_TY_VOID) {
            snprintf(ins->res, sizeof(ins->res), "%d", ps->next_anon_val++);
        }
    } else {
        /* Binary integer ops */
        one_ir_op_t bin = IR_OP_INVALID;
        if (strcmp(opw, "add") == 0) bin = IR_OP_ADD;
        else if (strcmp(opw, "sub") == 0) bin = IR_OP_SUB;
        else if (strcmp(opw, "mul") == 0) bin = IR_OP_MUL;
        else if (strcmp(opw, "sdiv") == 0) bin = IR_OP_SDIV;
        else if (strcmp(opw, "udiv") == 0) bin = IR_OP_UDIV;
        else if (strcmp(opw, "srem") == 0) bin = IR_OP_SREM;
        else if (strcmp(opw, "urem") == 0) bin = IR_OP_UREM;
        else if (strcmp(opw, "and") == 0) bin = IR_OP_AND;
        else if (strcmp(opw, "or") == 0) bin = IR_OP_OR;
        else if (strcmp(opw, "xor") == 0) bin = IR_OP_XOR;
        else if (strcmp(opw, "shl") == 0) bin = IR_OP_SHL;
        else if (strcmp(opw, "lshr") == 0) bin = IR_OP_LSHR;
        else if (strcmp(opw, "ashr") == 0) bin = IR_OP_ASHR;
        if (bin == IR_OP_INVALID) {
            free(ins);
            skip_line(ps);
            return 1;
        }
        ins->op = bin;
        skip_attrs(ps);
        ins->ty = parse_type(ps);
        parse_val(ps, ins->ty, &ins->ops[0]);
        match_char(ps, ',');
        parse_val(ps, ins->ty, &ins->ops[1]);
        ins->nops = 2;
    }

    (void)f;
    skip_comma_align_meta(ps);
    skip_line(ps);
    append_inst(bb, ins);
    return 1;
}

static int parse_func(parser_t *ps, int is_decl) {
    one_ir_func_t *f = (one_ir_func_t *)calloc(1, sizeof(*f));
    if (!f) return -1;
    f->is_decl = is_decl;
    skip_attrs(ps);
    f->ret_ty = parse_type(ps);
    if (!parse_name(ps, '@', f->name, sizeof(f->name))) { free(f); skip_line(ps); return 0; }
    ps->next_anon_val = 0;
    ps->next_anon_bb = 0;

    if (match_char(ps, '(')) {
        while (*ps->p && *ps->p != ')') {
            skip_ws(ps);
            if (*ps->p == ')') break;
            if (ps->p[0] == '.' && ps->p[1] == '.' && ps->p[2] == '.') {
                f->is_vararg = 1;
                ps->p += 3;
                break;
            }
            one_ir_type_t *pt = parse_type(ps);
            skip_attrs(ps);
            char pname[64] = {0};
            skip_ws(ps);
            if (*ps->p == '%') {
                parse_name(ps, '%', pname, sizeof(pname));
            } else if (!is_decl) {
                snprintf(pname, sizeof(pname), "%d", ps->next_anon_val++);
            }
            if (f->nparams < 16) {
                f->params[f->nparams].ty = pt;
                snprintf(f->params[f->nparams].name, sizeof(f->params[f->nparams].name), "%s", pname);
                f->nparams++;
            }
            if (!match_char(ps, ',')) break;
        }
        match_char(ps, ')');
    }

    if (is_decl) {
        skip_line(ps);
    } else {
        skip_attrs(ps);
        if (!match_char(ps, '{')) { free(f); skip_line(ps); return 0; }
        one_ir_bb_t *cur = NULL;
        for (;;) {
            skip_ws(ps);
            if (*ps->p == '}' || *ps->p == '\0') { if (*ps->p == '}') ps->p++; break; }
            /* Check label: `name:` */
            const char *save = ps->p;
            char lbl[64];
            if (parse_word(ps, lbl, sizeof(lbl)) && *ps->p == ':') {
                ps->p++;
                cur = append_bb(f, lbl);
                continue;
            }
            ps->p = save;
            if (!cur) cur = append_bb(f, "entry");
            if (parse_inst(ps, f, cur) <= 0) break;
        }
    }

    if (!ps->m->funcs) ps->m->funcs = f;
    else {
        one_ir_func_t *tail = ps->m->funcs;
        while (tail->next) tail = tail->next;
        tail->next = f;
    }
    return 0;
}

one_ir_mod_t *one_ir_parse(const char *src, char *errbuf, size_t errlen) {
    one_ir_mod_t *m = (one_ir_mod_t *)calloc(1, sizeof(*m));
    if (!m) return NULL;
    parser_t ps = { .p = src, .m = m, .err = errbuf, .errlen = errlen };
    while (*ps.p) {
        skip_ws(&ps);
        if (*ps.p == '\0') break;
        if (*ps.p == '@') {
            parse_global(&ps);
        } else if (peek_word(&ps, "define")) {
            char kw[16]; parse_word(&ps, kw, sizeof(kw));
            parse_func(&ps, 0);
        } else if (peek_word(&ps, "declare")) {
            char kw[16]; parse_word(&ps, kw, sizeof(kw));
            parse_func(&ps, 1);
        } else {
            skip_line(&ps);
        }
    }
    return m;
}

void one_ir_free(one_ir_mod_t *m) {
    if (!m) return;
    one_ir_global_t *g = m->globals;
    while (g) { one_ir_global_t *n = g->next; free(g->data); free(g); g = n; }
    one_ir_func_t *f = m->funcs;
    while (f) {
        one_ir_func_t *nf = f->next;
        one_ir_bb_t *bb = f->entry;
        while (bb) {
            one_ir_bb_t *nb = bb->next;
            one_ir_inst_t *ins = bb->first;
            while (ins) {
                one_ir_inst_t *ni = ins->next;
                free(ins->phi_in);
                free(ins->sw_cases);
                free(ins);
                ins = ni;
            }
            free(bb);
            bb = nb;
        }
        free(f);
        f = nf;
    }
    type_node_t *tn = (type_node_t *)m->types;
    while (tn) { type_node_t *nt = tn->next; free(tn); tn = nt; }
    free(m);
}

/* ---------------- Printer ---------------- */

static void print_val(const one_ir_val_t *v, FILE *fp) {
    if (v->kind == 0) fprintf(fp, "%lld", (long long)v->iconst);
    else if (v->kind == 1) fprintf(fp, "%%%s", v->name);
    else if (v->kind == 2) fprintf(fp, "@%s", v->name);
    else fputs("undef", fp);
}

static const char *icmp_name(one_ir_icmp_t p) {
    switch (p) {
    case IR_ICMP_EQ:  return "eq";
    case IR_ICMP_NE:  return "ne";
    case IR_ICMP_UGT: return "ugt";
    case IR_ICMP_UGE: return "uge";
    case IR_ICMP_ULT: return "ult";
    case IR_ICMP_ULE: return "ule";
    case IR_ICMP_SGT: return "sgt";
    case IR_ICMP_SGE: return "sge";
    case IR_ICMP_SLT: return "slt";
    case IR_ICMP_SLE: return "sle";
    }
    return "eq";
}

static const char *binop_name(one_ir_op_t op) {
    switch (op) {
    case IR_OP_ADD: return "add";
    case IR_OP_SUB: return "sub";
    case IR_OP_MUL: return "mul";
    case IR_OP_SDIV: return "sdiv";
    case IR_OP_UDIV: return "udiv";
    case IR_OP_SREM: return "srem";
    case IR_OP_UREM: return "urem";
    case IR_OP_AND: return "and";
    case IR_OP_OR: return "or";
    case IR_OP_XOR: return "xor";
    case IR_OP_SHL: return "shl";
    case IR_OP_LSHR: return "lshr";
    case IR_OP_ASHR: return "ashr";
    case IR_OP_ZEXT: return "zext";
    case IR_OP_SEXT: return "sext";
    case IR_OP_TRUNC: return "trunc";
    case IR_OP_PTRTOINT: return "ptrtoint";
    case IR_OP_INTTOPTR: return "inttoptr";
    case IR_OP_BITCAST: return "bitcast";
    default: return "nop";
    }
}

void one_ir_print(const one_ir_mod_t *m, FILE *fp) {
    char tb[64], tb2[64];
    for (one_ir_global_t *g = m->globals; g; g = g->next) {
        fmt_type(g->ty, tb, sizeof(tb));
        fprintf(fp, "@%s = %s %s zeroinitializer\n", g->name, g->is_const ? "constant" : "global", tb);
    }
    for (one_ir_func_t *f = m->funcs; f; f = f->next) {
        fmt_type(f->ret_ty, tb, sizeof(tb));
        fprintf(fp, "\n%s %s @%s(", f->is_decl ? "declare" : "define", tb, f->name);
        for (int i = 0; i < f->nparams; i++) {
            fmt_type(f->params[i].ty, tb2, sizeof(tb2));
            if (i > 0) fputs(", ", fp);
            fprintf(fp, "%s", tb2);
            if (!f->is_decl && f->params[i].name[0]) fprintf(fp, " %%%s", f->params[i].name);
        }
        if (f->is_vararg) {
            if (f->nparams > 0) fputs(", ", fp);
            fputs("...", fp);
        }
        if (f->is_decl) { fputs(")\n", fp); continue; }
        fputs(") {\n", fp);
        for (one_ir_bb_t *bb = f->entry; bb; bb = bb->next) {
            fprintf(fp, "%s:\n", bb->name);
            for (one_ir_inst_t *ins = bb->first; ins; ins = ins->next) {
                fputs("  ", fp);
                if (ins->res[0] && ins->op != IR_OP_STORE && ins->op != IR_OP_BR &&
                    ins->op != IR_OP_BR_COND && ins->op != IR_OP_SWITCH &&
                    ins->op != IR_OP_RET && ins->op != IR_OP_RET_VOID &&
                    ins->op != IR_OP_UNREACHABLE) {
                    fprintf(fp, "%%%s = ", ins->res);
                }
                fmt_type(ins->ty, tb, sizeof(tb));
                switch (ins->op) {
                case IR_OP_RET_VOID: fputs("ret void\n", fp); break;
                case IR_OP_UNREACHABLE: fputs("unreachable\n", fp); break;
                case IR_OP_RET:
                    fprintf(fp, "ret %s ", tb); print_val(&ins->ops[0], fp); fputc('\n', fp); break;
                case IR_OP_BR:
                    fprintf(fp, "br label %%%s\n", ins->target_bb); break;
                case IR_OP_BR_COND:
                    fputs("br i1 ", fp); print_val(&ins->ops[0], fp);
                    fprintf(fp, ", label %%%s, label %%%s\n", ins->target_bb, ins->false_bb); break;
                case IR_OP_ALLOCA:
                    fmt_type(ins->aux_ty, tb2, sizeof(tb2));
                    fprintf(fp, "alloca %s\n", tb2); break;
                case IR_OP_LOAD:
                    fprintf(fp, "load %s, ptr ", tb); print_val(&ins->ops[0], fp); fputc('\n', fp); break;
                case IR_OP_STORE:
                    fmt_type(ins->aux_ty, tb2, sizeof(tb2));
                    fprintf(fp, "store %s ", tb2); print_val(&ins->ops[0], fp);
                    fputs(", ptr ", fp); print_val(&ins->ops[1], fp); fputc('\n', fp); break;
                case IR_OP_ICMP:
                    fmt_type(ins->aux_ty, tb2, sizeof(tb2));
                    fprintf(fp, "icmp %s %s ", icmp_name(ins->pred), tb2);
                    print_val(&ins->ops[0], fp); fputs(", ", fp); print_val(&ins->ops[1], fp); fputc('\n', fp); break;
                case IR_OP_PHI:
                    fprintf(fp, "phi %s ", tb);
                    for (int i = 0; i < ins->nphi; i++) {
                        if (i > 0) fputs(", ", fp);
                        fputs("[ ", fp); print_val(&ins->phi_in[i].val, fp);
                        fprintf(fp, ", %%%s ]", ins->phi_in[i].bb);
                    }
                    fputc('\n', fp); break;
                case IR_OP_CALL:
                    fprintf(fp, "call %s @%s(", tb, ins->callee);
                    for (int i = 0; i < ins->nops; i++) {
                        fmt_type(ins->ops[i].ty, tb2, sizeof(tb2));
                        if (i > 0) fputs(", ", fp);
                        fprintf(fp, "%s ", tb2); print_val(&ins->ops[i], fp);
                    }
                    fputs(")\n", fp); break;
                case IR_OP_ZEXT: case IR_OP_SEXT: case IR_OP_TRUNC:
                case IR_OP_PTRTOINT: case IR_OP_INTTOPTR: case IR_OP_BITCAST:
                    fmt_type(ins->aux_ty, tb2, sizeof(tb2));
                    fprintf(fp, "%s %s ", binop_name(ins->op), tb2);
                    print_val(&ins->ops[0], fp); fprintf(fp, " to %s\n", tb); break;
                default:
                    fprintf(fp, "%s %s ", binop_name(ins->op), tb);
                    print_val(&ins->ops[0], fp); fputs(", ", fp); print_val(&ins->ops[1], fp); fputc('\n', fp); break;
                }
            }
        }
        fputs("}\n", fp);
    }
}

/* ---------------- Verifier ---------------- */

static int is_terminator(one_ir_op_t op) {
    return op == IR_OP_BR || op == IR_OP_BR_COND || op == IR_OP_SWITCH ||
           op == IR_OP_RET || op == IR_OP_RET_VOID || op == IR_OP_UNREACHABLE;
}

static int has_global_or_func(const one_ir_mod_t *m, const char *name) {
    for (one_ir_global_t *g = m->globals; g; g = g->next) if (strcmp(g->name, name) == 0) return 1;
    for (one_ir_func_t *f = m->funcs; f; f = f->next) if (strcmp(f->name, name) == 0) return 1;
    return 0;
}

static int bb_exists(const one_ir_func_t *f, const char *name) {
    for (one_ir_bb_t *bb = f->entry; bb; bb = bb->next) if (strcmp(bb->name, name) == 0) return 1;
    return 0;
}

static int bb_has_succ(const one_ir_bb_t *bb, const char *dst) {
    if (!bb || !bb->last) return 0;
    const one_ir_inst_t *t = bb->last;
    if (t->op == IR_OP_BR) return strcmp(t->target_bb, dst) == 0;
    if (t->op == IR_OP_BR_COND) return strcmp(t->target_bb, dst) == 0 || strcmp(t->false_bb, dst) == 0;
    if (t->op == IR_OP_SWITCH) {
        if (strcmp(t->target_bb, dst) == 0) return 1;
        for (int i = 0; i < t->nsw; i++) if (strcmp(t->sw_cases[i].bb, dst) == 0) return 1;
    }
    return 0;
}

int one_ir_verify(const one_ir_mod_t *m, char *errbuf, size_t errlen) {
    for (one_ir_func_t *f = m->funcs; f; f = f->next) {
        if (f->is_decl) continue;
        if (!f->entry) {
            set_err(errbuf, errlen, "function @%s has no basic blocks", f->name);
            return -1;
        }
        /* Check entry block has no predecessors */
        for (one_ir_bb_t *bb = f->entry; bb; bb = bb->next) {
            if (bb_has_succ(bb, f->entry->name)) {
                set_err(errbuf, errlen, "entry block %%%s in @%s has predecessor %%%s",
                        f->entry->name, f->name, bb->name);
                return -1;
            }
        }
        for (one_ir_bb_t *bb = f->entry; bb; bb = bb->next) {
            if (!bb->last || !is_terminator(bb->last->op)) {
                set_err(errbuf, errlen, "basic block %%%s in @%s missing terminator", bb->name, f->name);
                return -1;
            }
            int seen_non_phi = 0;
            for (one_ir_inst_t *ins = bb->first; ins; ins = ins->next) {
                if (ins->op == IR_OP_PHI) {
                    if (seen_non_phi) {
                        set_err(errbuf, errlen, "phi not at top of block %%%s in @%s", bb->name, f->name);
                        return -1;
                    }
                    /* Verify phi incoming blocks match predecessors */
                    int npreds = 0;
                    for (one_ir_bb_t *p = f->entry; p; p = p->next) {
                        if (bb_has_succ(p, bb->name)) npreds++;
                    }
                    if (ins->nphi != npreds) {
                        set_err(errbuf, errlen, "phi in %%%s has %d incoming values, expected %d",
                                bb->name, ins->nphi, npreds);
                        return -1;
                    }
                } else {
                    seen_non_phi = 1;
                }
                if (ins->op == IR_OP_RET && f->ret_ty && f->ret_ty->kind == IR_TY_VOID) {
                    set_err(errbuf, errlen, "void function @%s returns a value", f->name);
                    return -1;
                }
                if (ins->op == IR_OP_RET_VOID && f->ret_ty && f->ret_ty->kind != IR_TY_VOID) {
                    set_err(errbuf, errlen, "non-void function @%s has ret void", f->name);
                    return -1;
                }
                if (ins->op == IR_OP_BR && !bb_exists(f, ins->target_bb)) {
                    set_err(errbuf, errlen, "undefined label %%%s in @%s", ins->target_bb, f->name);
                    return -1;
                }
                if (ins->op == IR_OP_BR_COND) {
                    if (!bb_exists(f, ins->target_bb) || !bb_exists(f, ins->false_bb)) {
                        set_err(errbuf, errlen, "undefined branch target in @%s", f->name);
                        return -1;
                    }
                    if (ins->ops[0].ty && !(ins->ops[0].ty->kind == IR_TY_INT && ins->ops[0].ty->bits == 1)) {
                        set_err(errbuf, errlen, "br condition must be i1 in @%s", f->name);
                        return -1;
                    }
                }
                if (ins->op == IR_OP_SWITCH) {
                    for (int i = 0; i < ins->nsw; i++) {
                        for (int j = i + 1; j < ins->nsw; j++) {
                            if (ins->sw_cases[i].val == ins->sw_cases[j].val) {
                                set_err(errbuf, errlen, "duplicate switch case %lld in @%s",
                                        (long long)ins->sw_cases[i].val, f->name);
                                return -1;
                            }
                        }
                    }
                }
                for (int i = 0; i < ins->nops; i++) {
                    if (ins->ops[i].kind == 2 && !has_global_or_func(m, ins->ops[i].name)) {
                        set_err(errbuf, errlen, "undefined global @%s in @%s", ins->ops[i].name, f->name);
                        return -1;
                    }
                }
            }
        }
    }
    return 0;
}

/* ---------------- Interpreter (one-lli) ---------------- */

typedef struct {
    char name[64];
    int64_t val;
} env_slot_t;

typedef struct {
    env_slot_t slots[512];
    int count;
    uint8_t *stack;
    size_t stack_top;
    size_t stack_cap;
} frame_t;

static int64_t env_get(const frame_t *fr, const char *name) {
    for (int i = fr->count - 1; i >= 0; i--) {
        if (strcmp(fr->slots[i].name, name) == 0) return fr->slots[i].val;
    }
    return 0;
}

static void env_set(frame_t *fr, const char *name, int64_t val) {
    for (int i = fr->count - 1; i >= 0; i--) {
        if (strcmp(fr->slots[i].name, name) == 0) { fr->slots[i].val = val; return; }
    }
    if (fr->count < 512) {
        snprintf(fr->slots[fr->count].name, sizeof(fr->slots[fr->count].name), "%s", name);
        fr->slots[fr->count].val = val;
        fr->count++;
    }
}

static int64_t eval_val(const one_ir_mod_t *m, const frame_t *fr, const one_ir_val_t *v) {
    if (v->kind == 0) return v->iconst;
    if (v->kind == 1) return env_get(fr, v->name);
    if (v->kind == 2) {
        for (one_ir_global_t *g = m->globals; g; g = g->next) {
            if (strcmp(g->name, v->name) == 0) return (int64_t)(uintptr_t)g->data;
        }
        for (one_ir_func_t *f = m->funcs; f; f = f->next) {
            if (strcmp(f->name, v->name) == 0) return (int64_t)(uintptr_t)f;
        }
    }
    return 0;
}

static int64_t mask_bits(int64_t v, unsigned bits) {
    if (bits == 0 || bits >= 64) return v;
    return v & (int64_t)((1ULL << bits) - 1ULL);
}

static int64_t sext_bits(int64_t v, unsigned bits) {
    if (bits == 0 || bits >= 64) return v;
    unsigned sh = 64u - bits;
    return (v << sh) >> sh;
}

static int64_t run_builtin(const char *name, int64_t *args, int nargs) {
    if (strcmp(name, "putchar") == 0 && nargs >= 1) {
        return putchar((int)args[0]);
    }
    if (strcmp(name, "puts") == 0 && nargs >= 1) {
        return puts((const char *)(uintptr_t)args[0]);
    }
    if (strcmp(name, "printf") == 0 && nargs >= 1) {
        const char *fmt = (const char *)(uintptr_t)args[0];
        int ai = 1;
        for (const char *p = fmt; *p; p++) {
            if (*p != '%') { putchar(*p); continue; }
            p++;
            int is_long = 0;
            if (*p == 'l') { is_long = 1; p++; if (*p == 'l') p++; }
            if (*p == 'd' && ai < nargs) {
                if (is_long) printf("%ld", (long)args[ai++]);
                else printf("%d", (int)args[ai++]);
            } else if (*p == 'u' && ai < nargs) {
                if (is_long) printf("%lu", (unsigned long)args[ai++]);
                else printf("%u", (unsigned int)args[ai++]);
            } else if (*p == 'x' && ai < nargs) {
                if (is_long) printf("%lx", (unsigned long)args[ai++]);
                else printf("%x", (unsigned int)args[ai++]);
            } else if (*p == 's' && ai < nargs) {
                printf("%s", (const char *)(uintptr_t)args[ai++]);
            } else if (*p == 'c' && ai < nargs) {
                putchar((int)args[ai++]);
            } else if (*p == '%') {
                putchar('%');
            }
        }
        return 0;
    }
    if (strcmp(name, "malloc") == 0 && nargs >= 1) return (int64_t)(uintptr_t)malloc((size_t)args[0]);
    if (strcmp(name, "calloc") == 0 && nargs >= 2) return (int64_t)(uintptr_t)calloc((size_t)args[0], (size_t)args[1]);
    if (strcmp(name, "free") == 0 && nargs >= 1) { free((void *)(uintptr_t)args[0]); return 0; }
    if (strcmp(name, "memset") == 0 && nargs >= 3) return (int64_t)(uintptr_t)memset((void *)(uintptr_t)args[0], (int)args[1], (size_t)args[2]);
    if (strcmp(name, "memcpy") == 0 && nargs >= 3) return (int64_t)(uintptr_t)memcpy((void *)(uintptr_t)args[0], (const void *)(uintptr_t)args[1], (size_t)args[2]);
    return 0;
}

static one_ir_bb_t *find_bb(const one_ir_func_t *f, const char *name) {
    for (one_ir_bb_t *bb = f->entry; bb; bb = bb->next) {
        if (strcmp(bb->name, name) == 0) return bb;
    }
    return NULL;
}

static int64_t exec_func(const one_ir_mod_t *m, const one_ir_func_t *f, int64_t *args, int nargs) {
    if (!f || f->is_decl) return 0;
    frame_t fr;
    memset(&fr, 0, sizeof(fr));
    fr.stack_cap = 65536;
    fr.stack = (uint8_t *)calloc(1, fr.stack_cap);
    if (!fr.stack) return 0;

    for (int i = 0; i < f->nparams && i < nargs; i++) {
        env_set(&fr, f->params[i].name, args[i]);
    }

    one_ir_bb_t *prev_bb = NULL;
    one_ir_bb_t *cur = f->entry;
    int64_t ret_val = 0;

    while (cur) {
        one_ir_bb_t *next_bb = NULL;
        for (one_ir_inst_t *ins = cur->first; ins; ins = ins->next) {
            unsigned bits = (ins->ty && ins->ty->kind == IR_TY_INT) ? ins->ty->bits : 64u;
            switch (ins->op) {
            case IR_OP_PHI:
                if (prev_bb) {
                    for (int i = 0; i < ins->nphi; i++) {
                        if (strcmp(ins->phi_in[i].bb, prev_bb->name) == 0) {
                            env_set(&fr, ins->res, eval_val(m, &fr, &ins->phi_in[i].val));
                            break;
                        }
                    }
                }
                break;
            case IR_OP_ALLOCA: {
                size_t sz = (size_t)one_ir_type_size(ins->aux_ty);
                if (sz == 0) sz = 8;
                sz = (sz + 7u) & ~7u;
                uint8_t *ptr = fr.stack + fr.stack_top;
                fr.stack_top += sz;
                env_set(&fr, ins->res, (int64_t)(uintptr_t)ptr);
                break;
            }
            case IR_OP_LOAD: {
                uint8_t *p = (uint8_t *)(uintptr_t)eval_val(m, &fr, &ins->ops[0]);
                size_t sz = (size_t)one_ir_type_size(ins->ty);
                int64_t v = 0;
                if (p && sz > 0 && sz <= 8) memcpy(&v, p, sz);
                env_set(&fr, ins->res, v);
                break;
            }
            case IR_OP_STORE: {
                int64_t v = eval_val(m, &fr, &ins->ops[0]);
                uint8_t *p = (uint8_t *)(uintptr_t)eval_val(m, &fr, &ins->ops[1]);
                size_t sz = (size_t)one_ir_type_size(ins->aux_ty);
                if (p && sz > 0 && sz <= 8) memcpy(p, &v, sz);
                break;
            }
            case IR_OP_GEP: {
                int64_t base = eval_val(m, &fr, &ins->ops[0]);
                const one_ir_type_t *cur_ty = ins->aux_ty;
                int64_t off = 0;
                for (int i = 1; i < ins->nops; i++) {
                    int64_t idx = eval_val(m, &fr, &ins->ops[i]);
                    if (i == 1) {
                        off += idx * (int64_t)one_ir_type_size(cur_ty);
                    } else if (cur_ty && cur_ty->kind == IR_TY_ARRAY) {
                        cur_ty = cur_ty->elem;
                        off += idx * (int64_t)one_ir_type_size(cur_ty);
                    }
                }
                env_set(&fr, ins->res, base + off);
                break;
            }
            case IR_OP_ADD:  env_set(&fr, ins->res, mask_bits(eval_val(m, &fr, &ins->ops[0]) + eval_val(m, &fr, &ins->ops[1]), bits)); break;
            case IR_OP_SUB:  env_set(&fr, ins->res, mask_bits(eval_val(m, &fr, &ins->ops[0]) - eval_val(m, &fr, &ins->ops[1]), bits)); break;
            case IR_OP_MUL:  env_set(&fr, ins->res, mask_bits(eval_val(m, &fr, &ins->ops[0]) * eval_val(m, &fr, &ins->ops[1]), bits)); break;
            case IR_OP_AND:  env_set(&fr, ins->res, mask_bits(eval_val(m, &fr, &ins->ops[0]) & eval_val(m, &fr, &ins->ops[1]), bits)); break;
            case IR_OP_OR:   env_set(&fr, ins->res, mask_bits(eval_val(m, &fr, &ins->ops[0]) | eval_val(m, &fr, &ins->ops[1]), bits)); break;
            case IR_OP_XOR:  env_set(&fr, ins->res, mask_bits(eval_val(m, &fr, &ins->ops[0]) ^ eval_val(m, &fr, &ins->ops[1]), bits)); break;
            case IR_OP_SHL:  env_set(&fr, ins->res, mask_bits((int64_t)((uint64_t)eval_val(m, &fr, &ins->ops[0]) << (eval_val(m, &fr, &ins->ops[1]) & 63)), bits)); break;
            case IR_OP_LSHR: env_set(&fr, ins->res, (int64_t)((uint64_t)mask_bits(eval_val(m, &fr, &ins->ops[0]), bits) >> (eval_val(m, &fr, &ins->ops[1]) & 63))); break;
            case IR_OP_ASHR: env_set(&fr, ins->res, mask_bits(sext_bits(eval_val(m, &fr, &ins->ops[0]), bits) >> (eval_val(m, &fr, &ins->ops[1]) & 63), bits)); break;
            case IR_OP_SDIV: {
                int64_t a = sext_bits(eval_val(m, &fr, &ins->ops[0]), bits);
                int64_t b = sext_bits(eval_val(m, &fr, &ins->ops[1]), bits);
                env_set(&fr, ins->res, b ? mask_bits(a / b, bits) : 0);
                break;
            }
            case IR_OP_UDIV: {
                uint64_t a = (uint64_t)mask_bits(eval_val(m, &fr, &ins->ops[0]), bits);
                uint64_t b = (uint64_t)mask_bits(eval_val(m, &fr, &ins->ops[1]), bits);
                env_set(&fr, ins->res, b ? (int64_t)(a / b) : 0);
                break;
            }
            case IR_OP_SREM: {
                int64_t a = sext_bits(eval_val(m, &fr, &ins->ops[0]), bits);
                int64_t b = sext_bits(eval_val(m, &fr, &ins->ops[1]), bits);
                env_set(&fr, ins->res, b ? mask_bits(a % b, bits) : 0);
                break;
            }
            case IR_OP_UREM: {
                uint64_t a = (uint64_t)mask_bits(eval_val(m, &fr, &ins->ops[0]), bits);
                uint64_t b = (uint64_t)mask_bits(eval_val(m, &fr, &ins->ops[1]), bits);
                env_set(&fr, ins->res, b ? (int64_t)(a % b) : 0);
                break;
            }
            case IR_OP_ICMP: {
                unsigned abits = (ins->aux_ty && ins->aux_ty->kind == IR_TY_INT) ? ins->aux_ty->bits : 64u;
                int64_t sa = sext_bits(eval_val(m, &fr, &ins->ops[0]), abits);
                int64_t sb = sext_bits(eval_val(m, &fr, &ins->ops[1]), abits);
                uint64_t ua = (uint64_t)mask_bits(eval_val(m, &fr, &ins->ops[0]), abits);
                uint64_t ub = (uint64_t)mask_bits(eval_val(m, &fr, &ins->ops[1]), abits);
                int r = 0;
                switch (ins->pred) {
                case IR_ICMP_EQ:  r = (ua == ub); break;
                case IR_ICMP_NE:  r = (ua != ub); break;
                case IR_ICMP_UGT: r = (ua > ub); break;
                case IR_ICMP_UGE: r = (ua >= ub); break;
                case IR_ICMP_ULT: r = (ua < ub); break;
                case IR_ICMP_ULE: r = (ua <= ub); break;
                case IR_ICMP_SGT: r = (sa > sb); break;
                case IR_ICMP_SGE: r = (sa >= sb); break;
                case IR_ICMP_SLT: r = (sa < sb); break;
                case IR_ICMP_SLE: r = (sa <= sb); break;
                }
                env_set(&fr, ins->res, r);
                break;
            }
            case IR_OP_SELECT:
                env_set(&fr, ins->res, eval_val(m, &fr, &ins->ops[0]) ? eval_val(m, &fr, &ins->ops[1]) : eval_val(m, &fr, &ins->ops[2]));
                break;
            case IR_OP_ZEXT: {
                unsigned abits = (ins->aux_ty && ins->aux_ty->kind == IR_TY_INT) ? ins->aux_ty->bits : 64u;
                env_set(&fr, ins->res, mask_bits(eval_val(m, &fr, &ins->ops[0]), abits));
                break;
            }
            case IR_OP_SEXT: {
                unsigned abits = (ins->aux_ty && ins->aux_ty->kind == IR_TY_INT) ? ins->aux_ty->bits : 64u;
                env_set(&fr, ins->res, mask_bits(sext_bits(eval_val(m, &fr, &ins->ops[0]), abits), bits));
                break;
            }
            case IR_OP_TRUNC:
                env_set(&fr, ins->res, mask_bits(eval_val(m, &fr, &ins->ops[0]), bits));
                break;
            case IR_OP_PTRTOINT:
            case IR_OP_INTTOPTR:
            case IR_OP_BITCAST:
                env_set(&fr, ins->res, eval_val(m, &fr, &ins->ops[0]));
                break;
            case IR_OP_CALL: {
                int64_t cargs[8] = {0};
                for (int i = 0; i < ins->nops && i < 8; i++) cargs[i] = eval_val(m, &fr, &ins->ops[i]);
                const one_ir_func_t *target = NULL;
                if (ins->is_indirect_call) {
                    target = (const one_ir_func_t *)(uintptr_t)eval_val(m, &fr, &ins->call_fn_val);
                } else {
                    for (const one_ir_func_t *tf = m->funcs; tf; tf = tf->next) {
                        if (strcmp(tf->name, ins->callee) == 0) { target = tf; break; }
                    }
                }
                int64_t rv = 0;
                if (target && !target->is_decl) rv = exec_func(m, target, cargs, ins->nops);
                else rv = run_builtin(ins->callee, cargs, ins->nops);
                if (ins->res[0]) env_set(&fr, ins->res, rv);
                break;
            }
            case IR_OP_BR:
                next_bb = find_bb(f, ins->target_bb);
                break;
            case IR_OP_BR_COND:
                next_bb = find_bb(f, eval_val(m, &fr, &ins->ops[0]) ? ins->target_bb : ins->false_bb);
                break;
            case IR_OP_SWITCH: {
                int64_t sv = eval_val(m, &fr, &ins->ops[0]);
                const char *dst = ins->target_bb;
                for (int i = 0; i < ins->nsw; i++) {
                    if (ins->sw_cases[i].val == sv) { dst = ins->sw_cases[i].bb; break; }
                }
                next_bb = find_bb(f, dst);
                break;
            }
            case IR_OP_RET:
                ret_val = eval_val(m, &fr, &ins->ops[0]);
                free(fr.stack);
                return ret_val;
            case IR_OP_RET_VOID:
            case IR_OP_UNREACHABLE:
                free(fr.stack);
                return 0;
            default:
                break;
            }
            if (next_bb) break;
        }
        prev_bb = cur;
        cur = next_bb;
    }

    free(fr.stack);
    return ret_val;
}

int one_ir_run(const one_ir_mod_t *m, int argc, char **argv) {
    (void)argc; (void)argv;
    for (one_ir_func_t *f = m->funcs; f; f = f->next) {
        if (strcmp(f->name, "main") == 0) {
            return (int)exec_func(m, f, NULL, 0);
        }
    }
    return 1;
}
