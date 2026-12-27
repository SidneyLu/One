#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_tblgen.h"

/* ---------------- Memory helpers ---------------- */

static char *xstrdup(const char *s) {
    size_t n = strlen(s);
    char *p = (char *)malloc(n + 1);
    if (!p) { fputs("one-tblgen: out of memory\n", stderr); exit(1); }
    memcpy(p, s, n + 1);
    return p;
}

static char *xstrndup(const char *s, size_t n) {
    char *p = (char *)malloc(n + 1);
    if (!p) { fputs("one-tblgen: out of memory\n", stderr); exit(1); }
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static void *xcalloc(size_t n, size_t sz) {
    void *p = calloc(n, sz);
    if (!p) { fputs("one-tblgen: out of memory\n", stderr); exit(1); }
    return p;
}

static void *xrealloc(void *ptr, size_t sz) {
    void *p = realloc(ptr, sz);
    if (!p) { fputs("one-tblgen: out of memory\n", stderr); exit(1); }
    return p;
}

/* ---------------- Lexer ---------------- */

typedef enum {
    TK_EOF = 0,
    TK_ID,
    TK_STR,
    TK_INT,
    TK_BANG,    /* !id */
    TK_LBRACE,  /* { */
    TK_RBRACE,  /* } */
    TK_LBRACK,  /* [ */
    TK_RBRACK,  /* ] */
    TK_LPAREN,  /* ( */
    TK_RPAREN,  /* ) */
    TK_LANGLE,  /* < */
    TK_RANGLE,  /* > */
    TK_COMMA,   /* , */
    TK_SEMI,    /* ; */
    TK_COLON,   /* : */
    TK_EQUAL,   /* = */
    TK_DOT,     /* . */
    TK_HASH,    /* # */
    TK_MINUS,   /* - */
    TK_QUEST,   /* ? */
} tg_tok_kind_t;

typedef struct {
    tg_tok_kind_t kind;
    char *text;
    int64_t ival;
    int line;
    int col;
    int adj_prev; /* no whitespace immediately before this token (for paste #) */
} tg_tok_t;

typedef struct {
    tg_tok_t *data;
    size_t len;
    size_t cap;
} tg_tokvec_t;

static void tokvec_push(tg_tokvec_t *v, tg_tok_t t) {
    if (v->len == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 128;
        v->data = (tg_tok_t *)xrealloc(v->data, v->cap * sizeof(*v->data));
    }
    v->data[v->len++] = t;
}

static void tokvec_free(tg_tokvec_t *v) {
    for (size_t i = 0; i < v->len; i++) free(v->data[i].text);
    free(v->data);
    v->data = NULL;
    v->len = v->cap = 0;
}

static char *read_entire_file(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    if (sz < 0) { fclose(fp); return NULL; }
    fseek(fp, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(fp); return NULL; }
    size_t rd = fread(buf, 1, (size_t)sz, fp);
    buf[rd] = '\0';
    fclose(fp);
    return buf;
}

static int lex_source(const char *src, tg_tokvec_t *out) {
    const char *p = src;
    int line = 1, col = 1;
    int saw_space = 1;

    while (*p) {
        if (isspace((unsigned char)*p)) {
            if (*p == '\n') { line++; col = 1; } else { col++; }
            p++;
            saw_space = 1;
            continue;
        }
        if (p[0] == '/' && p[1] == '/') {
            while (*p && *p != '\n') p++;
            saw_space = 1;
            continue;
        }
        if (p[0] == '/' && p[1] == '*') {
            p += 2; col += 2;
            while (*p && !(p[0] == '*' && p[1] == '/')) {
                if (*p == '\n') { line++; col = 1; } else { col++; }
                p++;
            }
            if (*p) { p += 2; col += 2; }
            saw_space = 1;
            continue;
        }

        tg_tok_t tok;
        memset(&tok, 0, sizeof(tok));
        tok.line = line;
        tok.col = col;
        tok.adj_prev = !saw_space;
        saw_space = 0;

        if (*p == '"') {
            p++; col++;
            char *buf = (char *)malloc(strlen(p) + 1);
            size_t len = 0;
            while (*p && *p != '"') {
                if (*p == '\\' && p[1]) {
                    p++; col++;
                    switch (*p) {
                    case 'n': buf[len++] = '\n'; break;
                    case 't': buf[len++] = '\t'; break;
                    case 'r': buf[len++] = '\r'; break;
                    case '\\': buf[len++] = '\\'; break;
                    case '"': buf[len++] = '"'; break;
                    default: buf[len++] = *p; break;
                    }
                    p++; col++;
                } else {
                    buf[len++] = *p++;
                    col++;
                }
            }
            if (*p == '"') { p++; col++; }
            buf[len] = '\0';
            tok.kind = TK_STR;
            tok.text = buf;
            tokvec_push(out, tok);
            continue;
        }

        if (*p == '!' && (isalpha((unsigned char)p[1]) || p[1] == '_')) {
            const char *s = p + 1;
            p++; col++;
            while (isalnum((unsigned char)*p) || *p == '_') { p++; col++; }
            tok.kind = TK_BANG;
            tok.text = xstrndup(s, (size_t)(p - s));
            tokvec_push(out, tok);
            continue;
        }

        if (isdigit((unsigned char)*p)) {
            const char *s = p;
            int64_t val = 0;
            if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
                p += 2; col += 2;
                while (isxdigit((unsigned char)*p)) {
                    int d = isdigit((unsigned char)*p) ? (*p - '0') : (tolower((unsigned char)*p) - 'a' + 10);
                    val = (val << 4) | d;
                    p++; col++;
                }
            } else if (p[0] == '0' && (p[1] == 'b' || p[1] == 'B')) {
                p += 2; col += 2;
                while (*p == '0' || *p == '1') {
                    val = (val << 1) | (*p - '0');
                    p++; col++;
                }
            } else {
                while (isdigit((unsigned char)*p)) {
                    val = val * 10 + (*p - '0');
                    p++; col++;
                }
            }
            tok.kind = TK_INT;
            tok.ival = val;
            tok.text = xstrndup(s, (size_t)(p - s));
            tokvec_push(out, tok);
            continue;
        }

        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *s = p;
            while (isalnum((unsigned char)*p) || *p == '_') { p++; col++; }
            tok.kind = TK_ID;
            tok.text = xstrndup(s, (size_t)(p - s));
            tokvec_push(out, tok);
            continue;
        }

        char c = *p++; col++;
        switch (c) {
        case '{': tok.kind = TK_LBRACE; break;
        case '}': tok.kind = TK_RBRACE; break;
        case '[': tok.kind = TK_LBRACK; break;
        case ']': tok.kind = TK_RBRACK; break;
        case '(': tok.kind = TK_LPAREN; break;
        case ')': tok.kind = TK_RPAREN; break;
        case '<': tok.kind = TK_LANGLE; break;
        case '>': tok.kind = TK_RANGLE; break;
        case ',': tok.kind = TK_COMMA; break;
        case ';': tok.kind = TK_SEMI; break;
        case ':': tok.kind = TK_COLON; break;
        case '=': tok.kind = TK_EQUAL; break;
        case '.': tok.kind = TK_DOT; break;
        case '#': tok.kind = TK_HASH; break;
        case '-': tok.kind = TK_MINUS; break;
        case '?': tok.kind = TK_QUEST; break;
        default:
            fprintf(stderr, "one-tblgen:%d:%d: error: unexpected character '%c'\n", line, col - 1, c);
            return -1;
        }
        tok.text = xstrndup(&c, 1);
        tokvec_push(out, tok);
    }

    tg_tok_t eof;
    memset(&eof, 0, sizeof(eof));
    eof.kind = TK_EOF;
    eof.text = xstrdup("");
    eof.line = line;
    eof.col = col;
    tokvec_push(out, eof);
    return 0;
}

/* ---------------- IR: Types & Values ---------------- */

typedef enum {
    TG_BIT,
    TG_BITS,
    TG_INT,
    TG_STRING,
    TG_LIST,
    TG_REC,
} tg_type_kind_t;

typedef struct tg_type {
    tg_type_kind_t kind;
    int width;              /* for TG_BITS */
    struct tg_type *elem;   /* for TG_LIST */
    char *rec_name;         /* for TG_REC */
} tg_type_t;

static tg_type_t *type_new(tg_type_kind_t k) {
    tg_type_t *t = (tg_type_t *)xcalloc(1, sizeof(*t));
    t->kind = k;
    return t;
}

static tg_type_t *type_clone(const tg_type_t *t) {
    if (!t) return NULL;
    tg_type_t *c = type_new(t->kind);
    c->width = t->width;
    if (t->elem) c->elem = type_clone(t->elem);
    if (t->rec_name) c->rec_name = xstrdup(t->rec_name);
    return c;
}

static void type_free(tg_type_t *t) {
    if (!t) return;
    type_free(t->elem);
    free(t->rec_name);
    free(t);
}

static void type_print(const tg_type_t *t, FILE *out) {
    if (!t) { fputs("?", out); return; }
    switch (t->kind) {
    case TG_BIT:    fputs("bit", out); break;
    case TG_BITS:   fprintf(out, "bits<%d>", t->width); break;
    case TG_INT:    fputs("int", out); break;
    case TG_STRING: fputs("string", out); break;
    case TG_LIST:   fputs("list<", out); type_print(t->elem, out); fputc('>', out); break;
    case TG_REC:    fputs(t->rec_name ? t->rec_name : "?", out); break;
    }
}

typedef enum {
    VK_UNSET,
    VK_BIT,
    VK_INT,
    VK_STR,
    VK_BITS,
    VK_LIST,
    VK_REF,
    VK_BIT_SLICE,
    VK_CAST_BITS,
    VK_REC,
} tg_val_kind_t;

typedef struct tg_val {
    tg_val_kind_t kind;
    int64_t ival;
    char *sval;
    int bit_idx;
    int cast_width;
    struct tg_val *inner;
    struct tg_val **items; /* VK_BITS (LSB-first) or VK_LIST */
    size_t count;
} tg_val_t;

static tg_val_t *val_new(tg_val_kind_t k) {
    tg_val_t *v = (tg_val_t *)xcalloc(1, sizeof(*v));
    v->kind = k;
    return v;
}

static tg_val_t *val_unset(void) { return val_new(VK_UNSET); }

static tg_val_t *val_bit(int b) {
    tg_val_t *v = val_new(VK_BIT);
    v->ival = b ? 1 : 0;
    return v;
}

static tg_val_t *val_int(int64_t x) {
    tg_val_t *v = val_new(VK_INT);
    v->ival = x;
    return v;
}

static tg_val_t *val_str(const char *s) {
    tg_val_t *v = val_new(VK_STR);
    v->sval = xstrdup(s ? s : "");
    return v;
}

static tg_val_t *val_ref(const char *name) {
    tg_val_t *v = val_new(VK_REF);
    v->sval = xstrdup(name);
    return v;
}

static tg_val_t *val_rec(const char *name) {
    tg_val_t *v = val_new(VK_REC);
    v->sval = xstrdup(name);
    return v;
}

static tg_val_t *val_bits_from_int(int width, int64_t x) {
    tg_val_t *v = val_new(VK_BITS);
    v->count = (size_t)width;
    v->items = (tg_val_t **)xcalloc(v->count ? v->count : 1, sizeof(tg_val_t *));
    for (int i = 0; i < width; i++) {
        v->items[i] = val_bit((int)((x >> i) & 1));
    }
    return v;
}

static tg_val_t *val_bits_unset(int width) {
    tg_val_t *v = val_new(VK_BITS);
    v->count = (size_t)width;
    v->items = (tg_val_t **)xcalloc(v->count ? v->count : 1, sizeof(tg_val_t *));
    for (int i = 0; i < width; i++) {
        v->items[i] = val_unset();
    }
    return v;
}

static tg_val_t *val_slice(tg_val_t *base, int bit_idx) {
    tg_val_t *v = val_new(VK_BIT_SLICE);
    v->inner = base;
    v->bit_idx = bit_idx;
    return v;
}

static tg_val_t *val_cast_bits(int width, tg_val_t *inner) {
    tg_val_t *v = val_new(VK_CAST_BITS);
    v->cast_width = width;
    v->inner = inner;
    return v;
}

static tg_val_t *val_clone(const tg_val_t *v) {
    if (!v) return NULL;
    tg_val_t *c = val_new(v->kind);
    c->ival = v->ival;
    c->bit_idx = v->bit_idx;
    c->cast_width = v->cast_width;
    if (v->sval) c->sval = xstrdup(v->sval);
    if (v->inner) c->inner = val_clone(v->inner);
    if (v->count > 0) {
        c->count = v->count;
        c->items = (tg_val_t **)xcalloc(v->count, sizeof(tg_val_t *));
        for (size_t i = 0; i < v->count; i++) c->items[i] = val_clone(v->items[i]);
    }
    return c;
}

static void val_free(tg_val_t *v) {
    if (!v) return;
    free(v->sval);
    val_free(v->inner);
    for (size_t i = 0; i < v->count; i++) val_free(v->items[i]);
    free(v->items);
    free(v);
}

static void val_print(const tg_val_t *v, FILE *out) {
    if (!v) { fputc('?', out); return; }
    switch (v->kind) {
    case VK_UNSET: fputc('?', out); break;
    case VK_BIT:   fprintf(out, "%lld", (long long)v->ival); break;
    case VK_INT:   fprintf(out, "%lld", (long long)v->ival); break;
    case VK_STR:
        fputc('"', out);
        for (const char *p = v->sval; *p; p++) {
            if (*p == '"' || *p == '\\') { fputc('\\', out); fputc(*p, out); }
            else if (*p == '\n') fputs("\\n", out);
            else fputc(*p, out);
        }
        fputc('"', out);
        break;
    case VK_BITS:
        fputs("{ ", out);
        for (int i = (int)v->count - 1; i >= 0; i--) {
            val_print(v->items[i], out);
            if (i > 0) fputs(", ", out);
        }
        fputs(" }", out);
        break;
    case VK_LIST:
        fputc('[', out);
        for (size_t i = 0; i < v->count; i++) {
            val_print(v->items[i], out);
            if (i + 1 < v->count) fputs(", ", out);
        }
        fputc(']', out);
        break;
    case VK_REF:
    case VK_REC:
        fputs(v->sval ? v->sval : "?", out);
        break;
    case VK_BIT_SLICE:
        val_print(v->inner, out);
        fprintf(out, "{%d}", v->bit_idx);
        break;
    case VK_CAST_BITS:
        fprintf(out, "!cast<bits<%d>>(", v->cast_width);
        val_print(v->inner, out);
        fputc(')', out);
        break;
    }
}

static tg_val_t *coerce_to_type(tg_val_t *v, const tg_type_t *t, int in_class) {
    if (!v || !t) return v;
    if (t->kind == TG_BITS) {
        if (v->kind == VK_INT) {
            tg_val_t *b = val_bits_from_int(t->width, v->ival);
            val_free(v);
            return b;
        }
        if (v->kind == VK_BIT) {
            tg_val_t *b = val_bits_from_int(t->width, v->ival);
            val_free(v);
            return b;
        }
        if (v->kind == VK_UNSET) {
            val_free(v);
            return val_bits_unset(t->width);
        }
        if (v->kind == VK_REF && in_class) {
            tg_val_t *b = val_new(VK_BITS);
            b->count = (size_t)t->width;
            b->items = (tg_val_t **)xcalloc(b->count ? b->count : 1, sizeof(tg_val_t *));
            for (int i = 0; i < t->width; i++) {
                b->items[i] = val_slice(val_cast_bits(t->width, val_clone(v)), i);
            }
            val_free(v);
            return b;
        }
        if (v->kind == VK_BITS && (int)v->count != t->width) {
            tg_val_t *b = val_bits_unset(t->width);
            size_t n = v->count < b->count ? v->count : b->count;
            for (size_t i = 0; i < n; i++) {
                val_free(b->items[i]);
                b->items[i] = val_clone(v->items[i]);
            }
            val_free(v);
            return b;
        }
    } else if (t->kind == TG_BIT) {
        if (v->kind == VK_INT) {
            tg_val_t *b = val_bit(v->ival != 0);
            val_free(v);
            return b;
        }
        if (v->kind == VK_BITS && v->count == 1) {
            tg_val_t *b = val_clone(v->items[0]);
            val_free(v);
            return b;
        }
    }
    return v;
}

/* ---------------- Records & Multiclass ---------------- */

typedef struct {
    tg_type_t *type;
    char *name;
    tg_val_t *val;
} tg_field_t;

typedef struct {
    char *name;
    int is_class;
    tg_field_t *params;
    size_t param_count;
    char **supers;
    size_t super_count;
    tg_field_t *fields;
    size_t field_count;
} tg_rec_t;

typedef struct {
    char *name;
    int has_slice;
    int hi;
    int lo;
    tg_val_t *val;
} tg_let_t;

typedef struct {
    char *name;
    tg_type_t **param_types;
    char **param_names;
    size_t param_count;
    tg_tokvec_t body;
} tg_mc_t;

typedef struct {
    char *name;
    tg_val_t *val;
} tg_bind_t;

struct tg_ctx {
    char **inc_dirs;
    size_t inc_count;
    tg_rec_t **classes;
    size_t class_count;
    tg_rec_t **defs;
    size_t def_count;
    tg_mc_t **mcs;
    size_t mc_count;
    tg_let_t *lets;
    size_t let_count;
};

tg_ctx_t *tg_create(void) {
    return (tg_ctx_t *)xcalloc(1, sizeof(tg_ctx_t));
}

static void field_clear(tg_field_t *f) {
    type_free(f->type);
    free(f->name);
    val_free(f->val);
}

static void rec_free(tg_rec_t *r) {
    if (!r) return;
    free(r->name);
    for (size_t i = 0; i < r->param_count; i++) field_clear(&r->params[i]);
    free(r->params);
    for (size_t i = 0; i < r->super_count; i++) free(r->supers[i]);
    free(r->supers);
    for (size_t i = 0; i < r->field_count; i++) field_clear(&r->fields[i]);
    free(r->fields);
    free(r);
}

void tg_destroy(tg_ctx_t *ctx) {
    if (!ctx) return;
    for (size_t i = 0; i < ctx->inc_count; i++) free(ctx->inc_dirs[i]);
    free(ctx->inc_dirs);
    for (size_t i = 0; i < ctx->class_count; i++) rec_free(ctx->classes[i]);
    free(ctx->classes);
    for (size_t i = 0; i < ctx->def_count; i++) rec_free(ctx->defs[i]);
    free(ctx->defs);
    for (size_t i = 0; i < ctx->mc_count; i++) {
        tg_mc_t *m = ctx->mcs[i];
        free(m->name);
        for (size_t j = 0; j < m->param_count; j++) {
            type_free(m->param_types[j]);
            free(m->param_names[j]);
        }
        free(m->param_types);
        free(m->param_names);
        tokvec_free(&m->body);
        free(m);
    }
    free(ctx->mcs);
    for (size_t i = 0; i < ctx->let_count; i++) {
        free(ctx->lets[i].name);
        val_free(ctx->lets[i].val);
    }
    free(ctx->lets);
    free(ctx);
}

void tg_add_include_dir(tg_ctx_t *ctx, const char *dir) {
    ctx->inc_dirs = (char **)xrealloc(ctx->inc_dirs, (ctx->inc_count + 1) * sizeof(char *));
    ctx->inc_dirs[ctx->inc_count++] = xstrdup(dir);
}

static tg_rec_t *find_class(const tg_ctx_t *ctx, const char *name) {
    for (size_t i = 0; i < ctx->class_count; i++) {
        if (strcmp(ctx->classes[i]->name, name) == 0) return ctx->classes[i];
    }
    return NULL;
}

static tg_rec_t *find_def(const tg_ctx_t *ctx, const char *name) {
    for (size_t i = 0; i < ctx->def_count; i++) {
        if (strcmp(ctx->defs[i]->name, name) == 0) return ctx->defs[i];
    }
    return NULL;
}

static tg_mc_t *find_mc(const tg_ctx_t *ctx, const char *name) {
    for (size_t i = 0; i < ctx->mc_count; i++) {
        if (strcmp(ctx->mcs[i]->name, name) == 0) return ctx->mcs[i];
    }
    return NULL;
}

static tg_field_t *rec_find_field(tg_rec_t *r, const char *name) {
    for (size_t i = 0; i < r->field_count; i++) {
        if (strcmp(r->fields[i].name, name) == 0) return &r->fields[i];
    }
    return NULL;
}

static void rec_add_super(tg_rec_t *r, const char *name) {
    for (size_t i = 0; i < r->super_count; i++) {
        if (strcmp(r->supers[i], name) == 0) return;
    }
    r->supers = (char **)xrealloc(r->supers, (r->super_count + 1) * sizeof(char *));
    r->supers[r->super_count++] = xstrdup(name);
}

static void rec_set_field(tg_rec_t *r, const tg_type_t *type, const char *name, tg_val_t *val) {
    tg_field_t *f = rec_find_field(r, name);
    if (f) {
        val_free(f->val);
        f->val = coerce_to_type(val, f->type, r->is_class);
        return;
    }
    r->fields = (tg_field_t *)xrealloc(r->fields, (r->field_count + 1) * sizeof(*r->fields));
    f = &r->fields[r->field_count++];
    f->type = type_clone(type);
    f->name = xstrdup(name);
    f->val = coerce_to_type(val, f->type, r->is_class);
}

static void apply_bit_slice_assign(tg_rec_t *r, const char *name, int hi, int lo, const tg_val_t *src, int in_class) {
    tg_field_t *f = rec_find_field(r, name);
    if (!f || !f->val || f->val->kind != VK_BITS) return;
    int step = (hi >= lo) ? 1 : -1;
    int len = (hi >= lo) ? (hi - lo + 1) : (lo - hi + 1);
    for (int i = 0; i < len; i++) {
        int dst_bit = (hi >= lo) ? (lo + i) : (lo - i);
        if (dst_bit < 0 || (size_t)dst_bit >= f->val->count) continue;
        tg_val_t *bit_val = NULL;
        if (src->kind == VK_INT) {
            bit_val = val_bit((int)((src->ival >> i) & 1));
        } else if (src->kind == VK_BIT) {
            bit_val = val_bit((i == 0) ? (int)src->ival : 0);
        } else if (src->kind == VK_BITS) {
            bit_val = ((size_t)i < src->count) ? val_clone(src->items[i]) : val_bit(0);
        } else if (src->kind == VK_REF && in_class) {
            bit_val = val_slice(val_clone(src), i);
        } else {
            bit_val = val_unset();
        }
        val_free(f->val->items[dst_bit]);
        f->val->items[dst_bit] = bit_val;
    }
    (void)step;
}

static tg_val_t *subst_val(const tg_val_t *v, tg_rec_t *rec, const tg_bind_t *binds, size_t bind_count) {
    if (!v) return NULL;
    switch (v->kind) {
    case VK_REF: {
        for (size_t i = bind_count; i > 0; i--) {
            if (strcmp(binds[i - 1].name, v->sval) == 0) {
                return val_clone(binds[i - 1].val);
            }
        }
        if (rec && !rec->is_class) {
            tg_field_t *f = rec_find_field(rec, v->sval);
            if (f && f->val && f->val->kind != VK_REF) {
                return val_clone(f->val);
            }
        }
        return val_clone(v);
    }
    case VK_BIT_SLICE: {
        tg_val_t *base = subst_val(v->inner, rec, binds, bind_count);
        if (base->kind == VK_BITS && v->bit_idx >= 0 && (size_t)v->bit_idx < base->count) {
            tg_val_t *res = val_clone(base->items[v->bit_idx]);
            val_free(base);
            return res;
        }
        if (base->kind == VK_INT) {
            tg_val_t *res = val_bit((int)((base->ival >> v->bit_idx) & 1));
            val_free(base);
            return res;
        }
        if (base->kind == VK_CAST_BITS && base->inner && base->inner->kind == VK_INT) {
            tg_val_t *res = val_bit((int)((base->inner->ival >> v->bit_idx) & 1));
            val_free(base);
            return res;
        }
        tg_val_t *s = val_slice(base, v->bit_idx);
        return s;
    }
    case VK_CAST_BITS: {
        tg_val_t *inner = subst_val(v->inner, rec, binds, bind_count);
        if (inner->kind == VK_INT) {
            tg_val_t *b = val_bits_from_int(v->cast_width, inner->ival);
            val_free(inner);
            return b;
        }
        return val_cast_bits(v->cast_width, inner);
    }
    case VK_BITS: {
        tg_val_t *c = val_new(VK_BITS);
        c->count = v->count;
        c->items = (tg_val_t **)xcalloc(v->count ? v->count : 1, sizeof(tg_val_t *));
        for (size_t i = 0; i < v->count; i++) {
            c->items[i] = subst_val(v->items[i], rec, binds, bind_count);
        }
        return c;
    }
    case VK_LIST: {
        tg_val_t *c = val_new(VK_LIST);
        c->count = v->count;
        c->items = (tg_val_t **)xcalloc(v->count ? v->count : 1, sizeof(tg_val_t *));
        for (size_t i = 0; i < v->count; i++) {
            c->items[i] = subst_val(v->items[i], rec, binds, bind_count);
        }
        return c;
    }
    default:
        return val_clone(v);
    }
}

static void resolve_record_fields(tg_rec_t *r) {
    for (int pass = 0; pass < 3; pass++) {
        for (size_t i = 0; i < r->field_count; i++) {
            tg_val_t *nv = subst_val(r->fields[i].val, r, NULL, 0);
            val_free(r->fields[i].val);
            r->fields[i].val = coerce_to_type(nv, r->fields[i].type, r->is_class);
        }
    }
}

/* ---------------- Parser ---------------- */

typedef struct {
    tg_ctx_t *ctx;
    const tg_tokvec_t *toks;
    size_t pos;
    const tg_bind_t *env;
    size_t env_count;
    const char *cur_class;
    const char *defm_prefix;
} tg_parser_t;

static const tg_tok_t *peek(const tg_parser_t *p, size_t off) {
    size_t i = p->pos + off;
    if (i >= p->toks->len) return &p->toks->data[p->toks->len - 1];
    return &p->toks->data[i];
}

static const tg_tok_t *next_tok(tg_parser_t *p) {
    const tg_tok_t *t = peek(p, 0);
    if (p->pos + 1 < p->toks->len) p->pos++;
    return t;
}

static int accept_kind(tg_parser_t *p, tg_tok_kind_t k) {
    if (peek(p, 0)->kind == k) { next_tok(p); return 1; }
    return 0;
}

static int accept_kw(tg_parser_t *p, const char *kw) {
    if (peek(p, 0)->kind == TK_ID && strcmp(peek(p, 0)->text, kw) == 0) {
        next_tok(p);
        return 1;
    }
    return 0;
}

static tg_val_t *parse_expr(tg_parser_t *p, tg_rec_t *rec);

static tg_type_t *parse_type(tg_parser_t *p) {
    const tg_tok_t *t = next_tok(p);
    if (strcmp(t->text, "bit") == 0) return type_new(TG_BIT);
    if (strcmp(t->text, "int") == 0) return type_new(TG_INT);
    if (strcmp(t->text, "string") == 0) return type_new(TG_STRING);
    if (strcmp(t->text, "bits") == 0) {
        accept_kind(p, TK_LANGLE);
        int64_t w = next_tok(p)->ival;
        accept_kind(p, TK_RANGLE);
        tg_type_t *bt = type_new(TG_BITS);
        bt->width = (int)w;
        return bt;
    }
    if (strcmp(t->text, "list") == 0) {
        accept_kind(p, TK_LANGLE);
        tg_type_t *elem = parse_type(p);
        accept_kind(p, TK_RANGLE);
        tg_type_t *lt = type_new(TG_LIST);
        lt->elem = elem;
        return lt;
    }
    tg_type_t *rt = type_new(TG_REC);
    rt->rec_name = xstrdup(t->text);
    return rt;
}

static char *val_to_str(const tg_val_t *v) {
    char tmp[64];
    if (!v) return xstrdup("");
    if (v->kind == VK_STR) return xstrdup(v->sval);
    if (v->kind == VK_INT || v->kind == VK_BIT) {
        snprintf(tmp, sizeof(tmp), "%lld", (long long)v->ival);
        return xstrdup(tmp);
    }
    if (v->kind == VK_REF || v->kind == VK_REC) return xstrdup(v->sval);
    return xstrdup("");
}

static int64_t eval_int(const tg_val_t *v) {
    if (!v) return 0;
    if (v->kind == VK_INT || v->kind == VK_BIT) return v->ival;
    if (v->kind == VK_BITS) {
        int64_t r = 0;
        for (size_t i = 0; i < v->count && i < 64; i++) {
            if (v->items[i] && v->items[i]->kind == VK_BIT && v->items[i]->ival) {
                r |= (1LL << i);
            }
        }
        return r;
    }
    return 0;
}

static tg_val_t *eval_bang(tg_parser_t *p, const char *op, tg_rec_t *rec) {
    if (strcmp(op, "cast") == 0) {
        accept_kind(p, TK_LANGLE);
        tg_type_t *ty = parse_type(p);
        accept_kind(p, TK_RANGLE);
        accept_kind(p, TK_LPAREN);
        tg_val_t *arg = parse_expr(p, rec);
        accept_kind(p, TK_RPAREN);
        tg_val_t *res = NULL;
        if (ty->kind == TG_STRING) {
            char *s = val_to_str(arg);
            res = val_str(s);
            free(s);
        } else if (ty->kind == TG_INT) {
            res = val_int(eval_int(arg));
        } else if (ty->kind == TG_BITS) {
            res = coerce_to_type(val_clone(arg), ty, rec && rec->is_class);
        } else if (ty->kind == TG_REC && arg->kind == VK_STR) {
            res = val_rec(arg->sval);
        } else {
            res = val_clone(arg);
        }
        val_free(arg);
        type_free(ty);
        return res;
    }

    if (strcmp(op, "cond") == 0) {
        accept_kind(p, TK_LPAREN);
        tg_val_t *chosen = NULL;
        while (peek(p, 0)->kind != TK_RPAREN && peek(p, 0)->kind != TK_EOF) {
            tg_val_t *c = parse_expr(p, rec);
            accept_kind(p, TK_COLON);
            tg_val_t *v = parse_expr(p, rec);
            if (!chosen && eval_int(c) != 0) {
                chosen = v;
            } else {
                val_free(v);
            }
            val_free(c);
            if (!accept_kind(p, TK_COMMA)) break;
        }
        accept_kind(p, TK_RPAREN);
        return chosen ? chosen : val_unset();
    }

    accept_kind(p, TK_LPAREN);
    tg_val_t *args[16];
    size_t argc = 0;
    while (peek(p, 0)->kind != TK_RPAREN && peek(p, 0)->kind != TK_EOF) {
        tg_val_t *a = parse_expr(p, rec);
        if (argc < 16) args[argc++] = a; else val_free(a);
        if (!accept_kind(p, TK_COMMA)) break;
    }
    accept_kind(p, TK_RPAREN);

    tg_val_t *res = val_unset();
    if (strcmp(op, "add") == 0 && argc >= 2) {
        int64_t s = 0;
        for (size_t i = 0; i < argc; i++) s += eval_int(args[i]);
        res = val_int(s);
    } else if (strcmp(op, "sub") == 0 && argc == 2) {
        res = val_int(eval_int(args[0]) - eval_int(args[1]));
    } else if (strcmp(op, "mul") == 0 && argc >= 2) {
        int64_t s = 1;
        for (size_t i = 0; i < argc; i++) s *= eval_int(args[i]);
        res = val_int(s);
    } else if (strcmp(op, "shl") == 0 && argc == 2) {
        res = val_int((int64_t)((uint64_t)eval_int(args[0]) << eval_int(args[1])));
    } else if (strcmp(op, "srl") == 0 && argc == 2) {
        res = val_int((int64_t)((uint64_t)eval_int(args[0]) >> eval_int(args[1])));
    } else if (strcmp(op, "and") == 0 && argc >= 2) {
        int64_t s = eval_int(args[0]);
        for (size_t i = 1; i < argc; i++) s &= eval_int(args[i]);
        res = val_int(s);
    } else if (strcmp(op, "or") == 0 && argc >= 2) {
        int64_t s = eval_int(args[0]);
        for (size_t i = 1; i < argc; i++) s |= eval_int(args[i]);
        res = val_int(s);
    } else if (strcmp(op, "xor") == 0 && argc >= 2) {
        int64_t s = eval_int(args[0]);
        for (size_t i = 1; i < argc; i++) s ^= eval_int(args[i]);
        res = val_int(s);
    } else if (strcmp(op, "not") == 0 && argc == 1) {
        res = val_bit(eval_int(args[0]) == 0);
    } else if (strcmp(op, "eq") == 0 && argc == 2) {
        if (args[0]->kind == VK_STR && args[1]->kind == VK_STR)
            res = val_bit(strcmp(args[0]->sval, args[1]->sval) == 0);
        else
            res = val_bit(eval_int(args[0]) == eval_int(args[1]));
    } else if (strcmp(op, "ne") == 0 && argc == 2) {
        if (args[0]->kind == VK_STR && args[1]->kind == VK_STR)
            res = val_bit(strcmp(args[0]->sval, args[1]->sval) != 0);
        else
            res = val_bit(eval_int(args[0]) != eval_int(args[1]));
    } else if (strcmp(op, "lt") == 0 && argc == 2) {
        res = val_bit(eval_int(args[0]) < eval_int(args[1]));
    } else if (strcmp(op, "gt") == 0 && argc == 2) {
        res = val_bit(eval_int(args[0]) > eval_int(args[1]));
    } else if (strcmp(op, "if") == 0 && argc == 3) {
        res = eval_int(args[0]) ? val_clone(args[1]) : val_clone(args[2]);
    } else if (strcmp(op, "strconcat") == 0) {
        size_t total = 0;
        char *parts[16];
        for (size_t i = 0; i < argc; i++) {
            parts[i] = val_to_str(args[i]);
            total += strlen(parts[i]);
        }
        char *buf = (char *)malloc(total + 1);
        buf[0] = '\0';
        for (size_t i = 0; i < argc; i++) {
            strcat(buf, parts[i]);
            free(parts[i]);
        }
        res = val_str(buf);
        free(buf);
    } else if (strcmp(op, "size") == 0 && argc == 1) {
        if (args[0]->kind == VK_LIST) res = val_int((int64_t)args[0]->count);
        else if (args[0]->kind == VK_STR) res = val_int((int64_t)strlen(args[0]->sval));
        else res = val_int(0);
    } else if (strcmp(op, "head") == 0 && argc == 1 && args[0]->kind == VK_LIST && args[0]->count > 0) {
        res = val_clone(args[0]->items[0]);
    } else if (strcmp(op, "tail") == 0 && argc == 1 && args[0]->kind == VK_LIST) {
        tg_val_t *l = val_new(VK_LIST);
        if (args[0]->count > 1) {
            l->count = args[0]->count - 1;
            l->items = (tg_val_t **)xcalloc(l->count, sizeof(tg_val_t *));
            for (size_t i = 0; i < l->count; i++) l->items[i] = val_clone(args[0]->items[i + 1]);
        }
        res = l;
    } else if (strcmp(op, "listconcat") == 0) {
        size_t total = 0;
        for (size_t i = 0; i < argc; i++) {
            if (args[i]->kind == VK_LIST) total += args[i]->count;
        }
        tg_val_t *l = val_new(VK_LIST);
        l->count = total;
        l->items = (tg_val_t **)xcalloc(total ? total : 1, sizeof(tg_val_t *));
        size_t k = 0;
        for (size_t i = 0; i < argc; i++) {
            if (args[i]->kind == VK_LIST) {
                for (size_t j = 0; j < args[i]->count; j++) l->items[k++] = val_clone(args[i]->items[j]);
            }
        }
        res = l;
    }

    for (size_t i = 0; i < argc; i++) val_free(args[i]);
    return res;
}

static tg_val_t *lookup_name(const tg_parser_t *p, const char *name, tg_rec_t *rec) {
    for (size_t i = p->env_count; i > 0; i--) {
        if (strcmp(p->env[i - 1].name, name) == 0) {
            return val_clone(p->env[i - 1].val);
        }
    }
    if (rec) {
        if (rec->is_class) {
            for (size_t i = 0; i < rec->param_count; i++) {
                const char *pn = rec->params[i].name;
                const char *colon = strchr(pn, ':');
                if (strcmp(colon ? colon + 1 : pn, name) == 0) {
                    return val_ref(pn);
                }
            }
        }
        tg_field_t *f = rec_find_field(rec, name);
        if (f && f->val) {
            if (rec->is_class) return val_ref(name);
            return val_clone(f->val);
        }
    }
    if (find_def(p->ctx, name)) {
        return val_rec(name);
    }
    return val_ref(name);
}

static tg_val_t *parse_primary(tg_parser_t *p, tg_rec_t *rec) {
    const tg_tok_t *t = peek(p, 0);
    if (t->kind == TK_QUEST) { next_tok(p); return val_unset(); }
    if (t->kind == TK_MINUS) {
        next_tok(p);
        const tg_tok_t *n = next_tok(p);
        return val_int(-n->ival);
    }
    if (t->kind == TK_INT) { next_tok(p); return val_int(t->ival); }
    if (t->kind == TK_STR) { next_tok(p); return val_str(t->text); }
    if (t->kind == TK_BANG) {
        next_tok(p);
        return eval_bang(p, t->text, rec);
    }
    if (t->kind == TK_LBRACE) {
        next_tok(p);
        tg_val_t *items[128];
        size_t cnt = 0;
        while (peek(p, 0)->kind != TK_RBRACE && peek(p, 0)->kind != TK_EOF) {
            tg_val_t *it = parse_expr(p, rec);
            if (cnt < 128) items[cnt++] = it; else val_free(it);
            if (!accept_kind(p, TK_COMMA)) break;
        }
        accept_kind(p, TK_RBRACE);
        /* TableGen writes bits literal MSB-first: { 1, 0, 1, 1 } -> LSB-first */
        tg_val_t *b = val_new(VK_BITS);
        b->count = cnt;
        b->items = (tg_val_t **)xcalloc(cnt ? cnt : 1, sizeof(tg_val_t *));
        for (size_t i = 0; i < cnt; i++) {
            b->items[cnt - 1 - i] = items[i];
        }
        return b;
    }
    if (t->kind == TK_LBRACK) {
        next_tok(p);
        tg_val_t *l = val_new(VK_LIST);
        size_t cap = 0;
        while (peek(p, 0)->kind != TK_RBRACK && peek(p, 0)->kind != TK_EOF) {
            tg_val_t *it = parse_expr(p, rec);
            if (l->count == cap) {
                cap = cap ? cap * 2 : 8;
                l->items = (tg_val_t **)xrealloc(l->items, cap * sizeof(tg_val_t *));
            }
            l->items[l->count++] = it;
            if (!accept_kind(p, TK_COMMA)) break;
        }
        accept_kind(p, TK_RBRACK);
        return l;
    }
    if (t->kind == TK_ID) {
        next_tok(p);
        if (strcmp(t->text, "true") == 0) return val_bit(1);
        if (strcmp(t->text, "false") == 0) return val_bit(0);
        return lookup_name(p, t->text, rec);
    }
    next_tok(p);
    return val_unset();
}

static tg_val_t *parse_postfix(tg_parser_t *p, tg_rec_t *rec) {
    tg_val_t *v = parse_primary(p, rec);
    for (;;) {
        if (accept_kind(p, TK_DOT)) {
            const tg_tok_t *fld = next_tok(p);
            const char *rname = (v->kind == VK_REC || v->kind == VK_REF) ? v->sval : NULL;
            tg_rec_t *target = rname ? find_def(p->ctx, rname) : NULL;
            tg_val_t *nv = NULL;
            if (target) {
                tg_field_t *f = rec_find_field(target, fld->text);
                if (f && f->val) nv = val_clone(f->val);
            }
            val_free(v);
            v = nv ? nv : val_unset();
        } else if (accept_kind(p, TK_LBRACE)) {
            int64_t hi = next_tok(p)->ival;
            if (accept_kind(p, TK_MINUS)) {
                int64_t lo = next_tok(p)->ival;
                accept_kind(p, TK_RBRACE);
                int len = (hi >= lo) ? (int)(hi - lo + 1) : (int)(lo - hi + 1);
                tg_val_t *b = val_new(VK_BITS);
                b->count = (size_t)len;
                b->items = (tg_val_t **)xcalloc(b->count ? b->count : 1, sizeof(tg_val_t *));
                for (int i = 0; i < len; i++) {
                    int src_bit = (hi >= lo) ? (int)(lo + i) : (int)(lo - i);
                    if (v->kind == VK_BITS && src_bit >= 0 && (size_t)src_bit < v->count) {
                        b->items[i] = val_clone(v->items[src_bit]);
                    } else if (v->kind == VK_INT) {
                        b->items[i] = val_bit((int)((v->ival >> src_bit) & 1));
                    } else {
                        b->items[i] = val_slice(val_clone(v), src_bit);
                    }
                }
                val_free(v);
                v = b;
            } else {
                accept_kind(p, TK_RBRACE);
                tg_val_t *res = NULL;
                if (v->kind == VK_BITS && hi >= 0 && (size_t)hi < v->count) {
                    res = val_clone(v->items[hi]);
                } else if (v->kind == VK_INT) {
                    res = val_bit((int)((v->ival >> hi) & 1));
                } else {
                    res = val_slice(val_clone(v), (int)hi);
                }
                val_free(v);
                v = res;
            }
        } else {
            break;
        }
    }
    return v;
}

static tg_val_t *parse_expr(tg_parser_t *p, tg_rec_t *rec) {
    tg_val_t *v = parse_postfix(p, rec);
    while (accept_kind(p, TK_HASH)) {
        tg_val_t *rhs = parse_postfix(p, rec);
        char *ls = val_to_str(v);
        char *rs = val_to_str(rhs);
        char *cat = (char *)malloc(strlen(ls) + strlen(rs) + 1);
        strcpy(cat, ls);
        strcat(cat, rs);
        free(ls);
        free(rs);
        val_free(v);
        val_free(rhs);
        v = val_str(cat);
        free(cat);
    }
    return v;
}

static char *parse_rec_name(tg_parser_t *p, tg_rec_t *rec) {
    char buf[512];
    buf[0] = '\0';
    if (p->defm_prefix) {
        strncat(buf, p->defm_prefix, sizeof(buf) - 1);
    }
    if (peek(p, 0)->kind == TK_ID) {
        strncat(buf, next_tok(p)->text, sizeof(buf) - strlen(buf) - 1);
    }
    while (accept_kind(p, TK_HASH)) {
        tg_val_t *part = parse_postfix(p, rec);
        char *ps = val_to_str(part);
        strncat(buf, ps, sizeof(buf) - strlen(buf) - 1);
        free(ps);
        val_free(part);
    }
    return xstrdup(buf);
}

static void parse_template_args(tg_parser_t *p, tg_rec_t *rec, const char *prefix_name) {
    if (!accept_kind(p, TK_LANGLE)) return;
    while (peek(p, 0)->kind != TK_RANGLE && peek(p, 0)->kind != TK_EOF) {
        tg_type_t *ty = parse_type(p);
        const char *pname = next_tok(p)->text;
        tg_val_t *defv = accept_kind(p, TK_EQUAL) ? parse_expr(p, rec) : val_unset();
        defv = coerce_to_type(defv, ty, 1);
        char qname[256];
        snprintf(qname, sizeof(qname), "%s:%s", prefix_name, pname);
        rec->params = (tg_field_t *)xrealloc(rec->params, (rec->param_count + 1) * sizeof(*rec->params));
        tg_field_t *f = &rec->params[rec->param_count++];
        f->type = ty;
        f->name = xstrdup(qname);
        f->val = defv;
        if (!accept_kind(p, TK_COMMA)) break;
    }
    accept_kind(p, TK_RANGLE);
}

static void inherit_from_class(tg_parser_t *p, tg_rec_t *dst, const char *super_name,
                               tg_val_t **args, size_t argc) {
    tg_rec_t *sup = find_class(p->ctx, super_name);
    if (!sup) {
        fprintf(stderr, "one-tblgen: warning: unknown base class '%s'\n", super_name);
        return;
    }
    for (size_t i = 0; i < sup->super_count; i++) {
        rec_add_super(dst, sup->supers[i]);
    }
    rec_add_super(dst, sup->name);

    tg_bind_t binds[32];
    size_t bcnt = 0;
    for (size_t i = 0; i < sup->param_count && bcnt < 32; i++) {
        binds[bcnt].name = sup->params[i].name;
        binds[bcnt].val = (i < argc) ? args[i] : sup->params[i].val;
        bcnt++;
    }
    for (size_t i = 0; i < sup->field_count; i++) {
        tg_val_t *fv = subst_val(sup->fields[i].val, dst, binds, bcnt);
        rec_set_field(dst, sup->fields[i].type, sup->fields[i].name, fv);
    }
}

static void parse_super_list(tg_parser_t *p, tg_rec_t *rec) {
    if (!accept_kind(p, TK_COLON)) return;
    for (;;) {
        const char *sname = next_tok(p)->text;
        tg_val_t *args[32];
        size_t argc = 0;
        if (accept_kind(p, TK_LANGLE)) {
            while (peek(p, 0)->kind != TK_RANGLE && peek(p, 0)->kind != TK_EOF) {
                tg_val_t *a = parse_expr(p, rec);
                if (argc < 32) args[argc++] = a; else val_free(a);
                if (!accept_kind(p, TK_COMMA)) break;
            }
            accept_kind(p, TK_RANGLE);
        }
        inherit_from_class(p, rec, sname, args, argc);
        for (size_t i = 0; i < argc; i++) val_free(args[i]);
        if (!accept_kind(p, TK_COMMA)) break;
    }
}

static void parse_record_body(tg_parser_t *p, tg_rec_t *rec) {
    if (accept_kind(p, TK_SEMI)) return;
    if (!accept_kind(p, TK_LBRACE)) return;
    while (peek(p, 0)->kind != TK_RBRACE && peek(p, 0)->kind != TK_EOF) {
        if (accept_kw(p, "let")) {
            const char *fname = next_tok(p)->text;
            int has_slice = 0, hi = 0, lo = 0;
            if (accept_kind(p, TK_LBRACE)) {
                has_slice = 1;
                hi = (int)next_tok(p)->ival;
                lo = accept_kind(p, TK_MINUS) ? (int)next_tok(p)->ival : hi;
                accept_kind(p, TK_RBRACE);
            }
            accept_kind(p, TK_EQUAL);
            tg_val_t *val = parse_expr(p, rec);
            accept_kind(p, TK_SEMI);
            if (has_slice) {
                apply_bit_slice_assign(rec, fname, hi, lo, val, rec->is_class);
                val_free(val);
            } else {
                tg_field_t *f = rec_find_field(rec, fname);
                if (f) {
                    val_free(f->val);
                    f->val = coerce_to_type(val, f->type, rec->is_class);
                } else {
                    val_free(val);
                }
            }
        } else {
            tg_type_t *ty = parse_type(p);
            const char *fname = next_tok(p)->text;
            tg_val_t *val = accept_kind(p, TK_EQUAL) ? parse_expr(p, rec) : val_unset();
            accept_kind(p, TK_SEMI);
            rec_set_field(rec, ty, fname, val);
            type_free(ty);
        }
    }
    accept_kind(p, TK_RBRACE);
}

static void capture_stmt_or_block(tg_parser_t *p, tg_tokvec_t *out) {
    if (peek(p, 0)->kind == TK_LBRACE) {
        int depth = 0;
        next_tok(p); /* skip outer { */
        while (peek(p, 0)->kind != TK_EOF) {
            const tg_tok_t *t = peek(p, 0);
            if (t->kind == TK_LBRACE) depth++;
            else if (t->kind == TK_RBRACE) {
                if (depth == 0) { next_tok(p); break; }
                depth--;
            }
            tg_tok_t copy = *next_tok(p);
            copy.text = xstrdup(copy.text);
            tokvec_push(out, copy);
        }
    } else {
        int bdepth = 0;
        while (peek(p, 0)->kind != TK_EOF) {
            tg_tok_t copy = *next_tok(p);
            copy.text = xstrdup(copy.text);
            tokvec_push(out, copy);
            if (copy.kind == TK_LBRACE) bdepth++;
            else if (copy.kind == TK_RBRACE && bdepth > 0) {
                bdepth--;
                if (bdepth == 0) break;
            } else if (copy.kind == TK_SEMI && bdepth == 0) {
                break;
            }
        }
    }
    tg_tok_t eof;
    memset(&eof, 0, sizeof(eof));
    eof.kind = TK_EOF;
    eof.text = xstrdup("");
    tokvec_push(out, eof);
}

static void parse_top_level(tg_parser_t *p);

static void parse_top_stmt(tg_parser_t *p) {
    tg_ctx_t *ctx = p->ctx;
    if (accept_kw(p, "include")) {
        const char *fname = next_tok(p)->text;
        char full[1024];
        int ok = 0;
        if (tg_parse_file(ctx, fname) == 0) ok = 1;
        for (size_t i = 0; !ok && i < ctx->inc_count; i++) {
            snprintf(full, sizeof(full), "%s/%s", ctx->inc_dirs[i], fname);
            if (tg_parse_file(ctx, full) == 0) ok = 1;
        }
        return;
    }

    if (accept_kw(p, "class")) {
        const char *name = next_tok(p)->text;
        tg_rec_t *r = (tg_rec_t *)xcalloc(1, sizeof(*r));
        r->name = xstrdup(name);
        r->is_class = 1;
        parse_template_args(p, r, r->name);
        parse_super_list(p, r);
        parse_record_body(p, r);
        ctx->classes = (tg_rec_t **)xrealloc(ctx->classes, (ctx->class_count + 1) * sizeof(*ctx->classes));
        ctx->classes[ctx->class_count++] = r;
        return;
    }

    if (accept_kw(p, "def")) {
        char *name = parse_rec_name(p, NULL);
        tg_rec_t *r = (tg_rec_t *)xcalloc(1, sizeof(*r));
        r->name = name;
        r->is_class = 0;
        parse_super_list(p, r);
        /* Apply outer let stack after inheritance, before def body. */
        for (size_t i = 0; i < ctx->let_count; i++) {
            tg_let_t *lt = &ctx->lets[i];
            if (lt->has_slice) {
                apply_bit_slice_assign(r, lt->name, lt->hi, lt->lo, lt->val, 0);
            } else {
                tg_field_t *f = rec_find_field(r, lt->name);
                if (f) {
                    val_free(f->val);
                    f->val = coerce_to_type(val_clone(lt->val), f->type, 0);
                }
            }
        }
        parse_record_body(p, r);
        resolve_record_fields(r);
        ctx->defs = (tg_rec_t **)xrealloc(ctx->defs, (ctx->def_count + 1) * sizeof(*ctx->defs));
        ctx->defs[ctx->def_count++] = r;
        return;
    }

    if (accept_kw(p, "multiclass")) {
        const char *name = next_tok(p)->text;
        tg_mc_t *mc = (tg_mc_t *)xcalloc(1, sizeof(*mc));
        mc->name = xstrdup(name);
        if (accept_kind(p, TK_LANGLE)) {
            while (peek(p, 0)->kind != TK_RANGLE && peek(p, 0)->kind != TK_EOF) {
                tg_type_t *ty = parse_type(p);
                const char *pn = next_tok(p)->text;
                mc->param_types = (tg_type_t **)xrealloc(mc->param_types, (mc->param_count + 1) * sizeof(*mc->param_types));
                mc->param_names = (char **)xrealloc(mc->param_names, (mc->param_count + 1) * sizeof(*mc->param_names));
                mc->param_types[mc->param_count] = ty;
                mc->param_names[mc->param_count] = xstrdup(pn);
                mc->param_count++;
                if (!accept_kind(p, TK_COMMA)) break;
            }
            accept_kind(p, TK_RANGLE);
        }
        capture_stmt_or_block(p, &mc->body);
        ctx->mcs = (tg_mc_t **)xrealloc(ctx->mcs, (ctx->mc_count + 1) * sizeof(*ctx->mcs));
        ctx->mcs[ctx->mc_count++] = mc;
        return;
    }

    if (accept_kw(p, "defm")) {
        char *prefix = parse_rec_name(p, NULL);
        accept_kind(p, TK_COLON);
        const char *mc_name = next_tok(p)->text;
        tg_val_t *args[32];
        size_t argc = 0;
        if (accept_kind(p, TK_LANGLE)) {
            while (peek(p, 0)->kind != TK_RANGLE && peek(p, 0)->kind != TK_EOF) {
                tg_val_t *a = parse_expr(p, NULL);
                if (argc < 32) args[argc++] = a; else val_free(a);
                if (!accept_kind(p, TK_COMMA)) break;
            }
            accept_kind(p, TK_RANGLE);
        }
        accept_kind(p, TK_SEMI);
        tg_mc_t *mc = find_mc(ctx, mc_name);
        if (mc) {
            tg_bind_t binds[64];
            size_t bcnt = 0;
            for (size_t i = 0; i < p->env_count && bcnt < 64; i++) binds[bcnt++] = p->env[i];
            for (size_t i = 0; i < mc->param_count && i < argc && bcnt < 64; i++) {
                binds[bcnt].name = mc->param_names[i];
                binds[bcnt].val = args[i];
                bcnt++;
            }
            tg_parser_t sub;
            memset(&sub, 0, sizeof(sub));
            sub.ctx = ctx;
            sub.toks = &mc->body;
            sub.env = binds;
            sub.env_count = bcnt;
            sub.defm_prefix = prefix;
            parse_top_level(&sub);
        }
        for (size_t i = 0; i < argc; i++) val_free(args[i]);
        free(prefix);
        return;
    }

    if (accept_kw(p, "let")) {
        size_t saved = ctx->let_count;
        for (;;) {
            const char *fname = next_tok(p)->text;
            int has_slice = 0, hi = 0, lo = 0;
            if (accept_kind(p, TK_LBRACE)) {
                has_slice = 1;
                hi = (int)next_tok(p)->ival;
                lo = accept_kind(p, TK_MINUS) ? (int)next_tok(p)->ival : hi;
                accept_kind(p, TK_RBRACE);
            }
            accept_kind(p, TK_EQUAL);
            tg_val_t *val = parse_expr(p, NULL);
            ctx->lets = (tg_let_t *)xrealloc(ctx->lets, (ctx->let_count + 1) * sizeof(*ctx->lets));
            tg_let_t *lt = &ctx->lets[ctx->let_count++];
            lt->name = xstrdup(fname);
            lt->has_slice = has_slice;
            lt->hi = hi;
            lt->lo = lo;
            lt->val = val;
            if (!accept_kind(p, TK_COMMA)) break;
        }
        accept_kw(p, "in");
        if (accept_kind(p, TK_LBRACE)) {
            while (peek(p, 0)->kind != TK_RBRACE && peek(p, 0)->kind != TK_EOF) {
                parse_top_stmt(p);
            }
            accept_kind(p, TK_RBRACE);
        } else {
            parse_top_stmt(p);
        }
        while (ctx->let_count > saved) {
            ctx->let_count--;
            free(ctx->lets[ctx->let_count].name);
            val_free(ctx->lets[ctx->let_count].val);
        }
        return;
    }

    if (accept_kw(p, "foreach")) {
        const char *var = next_tok(p)->text;
        accept_kind(p, TK_EQUAL);
        tg_val_t *iter_vals[128];
        size_t iter_cnt = 0;
        if (peek(p, 0)->kind == TK_LBRACK) {
            tg_val_t *l = parse_expr(p, NULL);
            if (l->kind == VK_LIST) {
                for (size_t i = 0; i < l->count && iter_cnt < 128; i++) {
                    iter_vals[iter_cnt++] = val_clone(l->items[i]);
                }
            }
            val_free(l);
        } else {
            int64_t start = parse_expr(p, NULL)->ival;
            accept_kind(p, TK_MINUS);
            int64_t end = parse_expr(p, NULL)->ival;
            int64_t step = (end >= start) ? 1 : -1;
            for (int64_t x = start; iter_cnt < 128; x += step) {
                iter_vals[iter_cnt++] = val_int(x);
                if (x == end) break;
            }
        }
        accept_kw(p, "in");
        tg_tokvec_t body = {0};
        capture_stmt_or_block(p, &body);
        for (size_t i = 0; i < iter_cnt; i++) {
            tg_bind_t binds[64];
            size_t bcnt = 0;
            for (size_t j = 0; j < p->env_count && bcnt < 64; j++) binds[bcnt++] = p->env[j];
            if (bcnt < 64) {
                binds[bcnt].name = xstrdup(var);
                binds[bcnt].val = iter_vals[i];
                bcnt++;
            }
            tg_parser_t sub;
            memset(&sub, 0, sizeof(sub));
            sub.ctx = ctx;
            sub.toks = &body;
            sub.env = binds;
            sub.env_count = bcnt;
            sub.defm_prefix = p->defm_prefix;
            parse_top_level(&sub);
            free(binds[bcnt - 1].name);
            val_free(iter_vals[i]);
        }
        tokvec_free(&body);
        return;
    }

    /* Skip unexpected token to avoid infinite loop. */
    (void)next_tok(p);
}

static void parse_top_level(tg_parser_t *p) {
    while (peek(p, 0)->kind != TK_EOF) {
        parse_top_stmt(p);
    }
}

int tg_parse_file(tg_ctx_t *ctx, const char *path) {
    char *src = read_entire_file(path);
    if (!src) return -1;
    tg_tokvec_t toks = {0};
    if (lex_source(src, &toks) != 0) {
        free(src);
        tokvec_free(&toks);
        return -1;
    }
    free(src);
    tg_parser_t p;
    memset(&p, 0, sizeof(p));
    p.ctx = ctx;
    p.toks = &toks;
    parse_top_level(&p);
    tokvec_free(&toks);
    return 0;
}

/* ---------------- Printer ---------------- */

static int cmp_rec_ptr(const void *a, const void *b) {
    const tg_rec_t *ra = *(const tg_rec_t *const *)a;
    const tg_rec_t *rb = *(const tg_rec_t *const *)b;
    return strcmp(ra->name, rb->name);
}

static void print_rec(const tg_rec_t *r, FILE *out) {
    if (r->is_class) {
        fprintf(out, "class %s", r->name);
        if (r->param_count > 0) {
            fputc('<', out);
            for (size_t i = 0; i < r->param_count; i++) {
                type_print(r->params[i].type, out);
                fprintf(out, " %s = ", r->params[i].name);
                val_print(r->params[i].val, out);
                if (i + 1 < r->param_count) fputs(", ", out);
            }
            fputc('>', out);
        }
        fputs(" {", out);
    } else {
        fprintf(out, "def %s {", r->name);
    }
    if (r->super_count > 0) {
        fputs("\t//", out);
        for (size_t i = 0; i < r->super_count; i++) {
            fprintf(out, " %s", r->supers[i]);
        }
    }
    fputc('\n', out);
    for (size_t i = 0; i < r->field_count; i++) {
        fputs("  ", out);
        type_print(r->fields[i].type, out);
        fprintf(out, " %s = ", r->fields[i].name);
        val_print(r->fields[i].val, out);
        fputs(";\n", out);
    }
    fputs("}\n", out);
}

void tg_print_records(const tg_ctx_t *ctx, FILE *out) {
    fputs("------------- Classes -----------------\n", out);
    if (ctx->class_count > 0) {
        tg_rec_t **sorted = (tg_rec_t **)malloc(ctx->class_count * sizeof(*sorted));
        memcpy(sorted, ctx->classes, ctx->class_count * sizeof(*sorted));
        qsort(sorted, ctx->class_count, sizeof(*sorted), cmp_rec_ptr);
        for (size_t i = 0; i < ctx->class_count; i++) print_rec(sorted[i], out);
        free(sorted);
    }
    fputs("------------- Defs -----------------\n", out);
    if (ctx->def_count > 0) {
        tg_rec_t **sorted = (tg_rec_t **)malloc(ctx->def_count * sizeof(*sorted));
        memcpy(sorted, ctx->defs, ctx->def_count * sizeof(*sorted));
        qsort(sorted, ctx->def_count, sizeof(*sorted), cmp_rec_ptr);
        for (size_t i = 0; i < ctx->def_count; i++) print_rec(sorted[i], out);
        free(sorted);
    }
}
