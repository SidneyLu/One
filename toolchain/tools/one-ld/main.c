#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_elf.h"

#define MAX_OBJS     256
#define MAX_ISECS    4096
#define MAX_OSECS    64
#define MAX_GSYMS    4096
#define MAX_PATS     64
#define MAX_SSYMS    128

static uint64_t align_up(uint64_t v, uint64_t a) {
    if (a <= 1) return v;
    return (v + a - 1ULL) & ~(a - 1ULL);
}

static uint16_t rd16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static void wr32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void wr64(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }

/* ---------------- Input objects ---------------- */

typedef struct {
    char *name;
    uint8_t *data;
    size_t size;
    one_elf64_ehdr_t ehdr;
    one_elf64_shdr_t *shdrs;
    int symtab_idx;
    uint32_t strtab_idx;
    uint32_t shstrtab_idx;
    int isec_base;
} ld_obj_t;

typedef struct {
    int obj_idx;
    uint32_t sh_idx;
    const char *name;
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_align;
    uint64_t size;
    const uint8_t *data; /* NULL for NOBITS */
    int osec_idx;        /* -1 if discarded/unassigned */
    uint64_t osec_off;
    uint64_t vaddr;
} ld_isec_t;

typedef struct {
    char name[64];
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_align;
    uint64_t vaddr;
    uint64_t lma;
    uint64_t size;
    uint64_t file_off;
    uint8_t *data;
    int is_discard;
    int elf_sh_idx;
    int has_explicit_lma;
    int is_nobits;
} ld_osec_t;

typedef struct {
    char name[128];
    int defined;
    int weak;
    int is_abs;
    uint64_t value;      /* final vaddr or ABS value */
    int isec_idx;        /* -1 if script/abs/undef */
    uint64_t sym_off;    /* offset in input section */
    uint64_t size;
    uint8_t type;
    int obj_idx;
    int osec_idx;        /* for script symbols inside output section */
} ld_gsym_t;

typedef struct {
    char name[128];
    uint64_t val;
    int is_abs;
    int provide;
    int osec_idx;
} ld_ssym_t;

typedef struct {
    ld_obj_t objs[MAX_OBJS];
    int obj_count;
    ld_isec_t isecs[MAX_ISECS];
    int isec_count;
    ld_osec_t osecs[MAX_OSECS];
    int osec_count;
    ld_gsym_t gsyms[MAX_GSYMS];
    int gsym_count;
    ld_ssym_t ssyms[MAX_SSYMS];
    int ssym_count;
    char entry_name[128];
    uint64_t image_base;
    uint64_t page_size;
    int errors;
} ld_ctx_t;

static int parse_obj_mem(ld_ctx_t *ctx, const char *name, const uint8_t *buf, size_t sz, int *obj_idx_out) {
    if (sz < 64 || buf[0] != 0x7f || buf[1] != 'E' || buf[2] != 'L' || buf[3] != 'F' ||
        buf[4] != ONE_ELFCLASS64 || buf[5] != ONE_ELFDATA2LSB) {
        return -1;
    }
    if (ctx->obj_count >= MAX_OBJS) return -1;
    int oi = ctx->obj_count++;
    ld_obj_t *o = &ctx->objs[oi];
    memset(o, 0, sizeof(*o));
    o->name = strdup(name);
    o->data = (uint8_t *)malloc(sz);
    memcpy(o->data, buf, sz);
    o->size = sz;
    o->ehdr.e_type = rd16(buf + 16);
    o->ehdr.e_machine = rd16(buf + 18);
    o->ehdr.e_shoff = rd64(buf + 40);
    o->ehdr.e_shentsize = rd16(buf + 58);
    o->ehdr.e_shnum = rd16(buf + 60);
    o->ehdr.e_shstrndx = rd16(buf + 62);
    o->shstrtab_idx = o->ehdr.e_shstrndx;
    o->symtab_idx = -1;
    o->shdrs = (one_elf64_shdr_t *)calloc(o->ehdr.e_shnum, sizeof(*o->shdrs));
    for (uint16_t i = 0; i < o->ehdr.e_shnum; i++) {
        const uint8_t *s = buf + o->ehdr.e_shoff + (uint64_t)i * o->ehdr.e_shentsize;
        o->shdrs[i].sh_name = rd32(s + 0);
        o->shdrs[i].sh_type = rd32(s + 4);
        o->shdrs[i].sh_flags = rd64(s + 8);
        o->shdrs[i].sh_addr = rd64(s + 16);
        o->shdrs[i].sh_offset = rd64(s + 24);
        o->shdrs[i].sh_size = rd64(s + 32);
        o->shdrs[i].sh_link = rd32(s + 40);
        o->shdrs[i].sh_info = rd32(s + 44);
        o->shdrs[i].sh_addralign = rd64(s + 48);
        o->shdrs[i].sh_entsize = rd64(s + 56);
        if (o->shdrs[i].sh_type == ONE_SHT_SYMTAB) {
            o->symtab_idx = (int)i;
            o->strtab_idx = o->shdrs[i].sh_link;
        }
    }
    o->isec_base = ctx->isec_count;
    const char *shstr = (const char *)(o->data + o->shdrs[o->shstrtab_idx].sh_offset);
    for (uint16_t i = 0; i < o->ehdr.e_shnum; i++) {
        if (ctx->isec_count >= MAX_ISECS) break;
        ld_isec_t *is = &ctx->isecs[ctx->isec_count++];
        memset(is, 0, sizeof(*is));
        is->obj_idx = oi;
        is->sh_idx = i;
        is->name = shstr + o->shdrs[i].sh_name;
        is->sh_type = o->shdrs[i].sh_type;
        is->sh_flags = o->shdrs[i].sh_flags;
        is->sh_align = o->shdrs[i].sh_addralign ? o->shdrs[i].sh_addralign : 1;
        is->size = o->shdrs[i].sh_size;
        is->data = (is->sh_type == ONE_SHT_NOBITS) ? NULL : (o->data + o->shdrs[i].sh_offset);
        is->osec_idx = -1;
    }
    if (obj_idx_out) *obj_idx_out = oi;
    return 0;
}

static const char *obj_str(const ld_obj_t *o, uint32_t off) {
    return (const char *)(o->data + o->shdrs[o->strtab_idx].sh_offset + off);
}

static int find_gsym(const ld_ctx_t *ctx, const char *name) {
    for (int i = 0; i < ctx->gsym_count; i++) {
        if (strcmp(ctx->gsyms[i].name, name) == 0) return i;
    }
    return -1;
}

static int find_or_add_gsym(ld_ctx_t *ctx, const char *name) {
    int idx = find_gsym(ctx, name);
    if (idx >= 0) return idx;
    if (ctx->gsym_count >= MAX_GSYMS) return -1;
    idx = ctx->gsym_count++;
    memset(&ctx->gsyms[idx], 0, sizeof(ctx->gsyms[idx]));
    strncpy(ctx->gsyms[idx].name, name, sizeof(ctx->gsyms[idx].name) - 1);
    ctx->gsyms[idx].isec_idx = -1;
    ctx->gsyms[idx].osec_idx = -1;
    return idx;
}

static int add_obj_symbols(ld_ctx_t *ctx, int oi) {
    const ld_obj_t *o = &ctx->objs[oi];
    if (o->symtab_idx < 0) return 0;
    const one_elf64_shdr_t *sym_sh = &o->shdrs[o->symtab_idx];
    size_t n = (size_t)(sym_sh->sh_size / sym_sh->sh_entsize);
    for (size_t j = 1; j < n; j++) {
        const uint8_t *p = o->data + sym_sh->sh_offset + j * sym_sh->sh_entsize;
        uint32_t st_name = rd32(p + 0);
        uint8_t st_info = p[4];
        uint16_t st_shndx = rd16(p + 6);
        uint64_t st_val = rd64(p + 8);
        uint64_t st_sz = rd64(p + 16);
        uint8_t bind = ONE_ELF64_ST_BIND(st_info);
        uint8_t type = ONE_ELF64_ST_TYPE(st_info);
        if (bind != ONE_STB_GLOBAL && bind != ONE_STB_WEAK) continue;
        const char *name = obj_str(o, st_name);
        if (!name || !*name) continue;
        int gi = find_or_add_gsym(ctx, name);
        ld_gsym_t *g = &ctx->gsyms[gi];
        int is_def = (st_shndx != ONE_SHN_UNDEF);
        int is_weak = (bind == ONE_STB_WEAK);
        if (is_def) {
            if (g->defined && !g->weak && !is_weak) {
                fprintf(stderr, "one-ld: error: duplicate symbol: %s\n", name);
                ctx->errors++;
                return -1;
            }
            if (!g->defined || (g->weak && !is_weak)) {
                g->defined = 1;
                g->weak = is_weak;
                g->is_abs = (st_shndx == ONE_SHN_ABS);
                g->value = st_val;
                g->sym_off = st_val;
                g->size = st_sz;
                g->type = type;
                g->obj_idx = oi;
                g->isec_idx = (st_shndx == ONE_SHN_ABS) ? -1 : (o->isec_base + (int)st_shndx);
            }
        } else if (is_weak && !g->defined) {
            g->weak = 1;
        }
    }
    return 0;
}

static uint8_t *read_entire_file(const char *path, size_t *sz_out) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    if (sz < 0) { fclose(fp); return NULL; }
    fseek(fp, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1);
    if (!buf) { fclose(fp); return NULL; }
    *sz_out = fread(buf, 1, (size_t)sz, fp);
    buf[*sz_out] = '\0';
    fclose(fp);
    return buf;
}

static int load_archive(ld_ctx_t *ctx, const char *path, const uint8_t *buf, size_t sz) {
    /* Extract members that define currently undefined global symbols until fixpoint. */
    typedef struct { const uint8_t *data; size_t size; char name[64]; int loaded; } mem_t;
    mem_t mems[256];
    int mcnt = 0;
    const char *longtab = NULL;
    size_t longsz = 0;
    size_t pos = 8;
    while (pos + 60 <= sz && mcnt < 256) {
        const char *hdr = (const char *)(buf + pos);
        char ssz[11]; memcpy(ssz, hdr + 48, 10); ssz[10] = '\0';
        size_t msz = (size_t)strtoull(ssz, NULL, 10);
        const uint8_t *mdata = buf + pos + 60;
        if (pos + 60 + msz > sz) break;
        if (hdr[0] == '/' && hdr[1] == ' ') {
            /* symbol table */
        } else if (hdr[0] == '/' && hdr[1] == '/') {
            longtab = (const char *)mdata;
            longsz = msz;
        } else {
            mem_t *m = &mems[mcnt++];
            m->data = mdata;
            m->size = msz;
            m->loaded = 0;
            if (hdr[0] == '/' && hdr[1] >= '0' && hdr[1] <= '9' && longtab) {
                size_t lo = (size_t)strtoull(hdr + 1, NULL, 10);
                size_t k = 0;
                while (lo + k < longsz && longtab[lo + k] != '/' && longtab[lo + k] != '\n' && k < 63) {
                    m->name[k] = longtab[lo + k]; k++;
                }
                m->name[k] = '\0';
            } else {
                size_t k = 0;
                while (k < 16 && hdr[k] != '/' && hdr[k] != '\0') { m->name[k] = hdr[k]; k++; }
                while (k > 0 && m->name[k - 1] == ' ') k--;
                m->name[k] = '\0';
            }
        }
        pos += 60 + msz + (msz & 1);
    }

    int changed = 1;
    while (changed) {
        changed = 0;
        for (int mi = 0; mi < mcnt; mi++) {
            if (mems[mi].loaded) continue;
            const uint8_t *d = mems[mi].data;
            size_t ms = mems[mi].size;
            if (ms < 64 || d[0] != 0x7f || d[1] != 'E' || d[2] != 'L' || d[3] != 'F') continue;
            uint64_t shoff = rd64(d + 40);
            uint16_t shent = rd16(d + 58), shnum = rd16(d + 60);
            int needed = 0;
            for (uint16_t i = 0; i < shnum && !needed; i++) {
                const uint8_t *sh = d + shoff + (uint64_t)i * shent;
                if (rd32(sh + 4) != ONE_SHT_SYMTAB) continue;
                uint64_t soff = rd64(sh + 24), ssz = rd64(sh + 32), sent = rd64(sh + 56);
                uint32_t link = rd32(sh + 40);
                const uint8_t *str_sh = d + shoff + (uint64_t)link * shent;
                const char *strtab = (const char *)(d + rd64(str_sh + 24));
                size_t ns = (size_t)(ssz / sent);
                for (size_t j = 1; j < ns; j++) {
                    const uint8_t *sym = d + soff + j * sent;
                    uint8_t bind = ONE_ELF64_ST_BIND(sym[4]);
                    uint16_t shndx = rd16(sym + 6);
                    if ((bind != ONE_STB_GLOBAL && bind != ONE_STB_WEAK) || shndx == ONE_SHN_UNDEF) continue;
                    const char *sn = strtab + rd32(sym + 0);
                    int gi = find_gsym(ctx, sn);
                    if (gi >= 0 && !ctx->gsyms[gi].defined) { needed = 1; break; }
                    if (strcmp(sn, ctx->entry_name) == 0 && (gi < 0 || !ctx->gsyms[gi].defined)) { needed = 1; break; }
                }
            }
            if (needed) {
                int oi = -1;
                char full[128];
                snprintf(full, sizeof(full), "%s(%s)", path, mems[mi].name);
                if (parse_obj_mem(ctx, full, d, ms, &oi) == 0) {
                    add_obj_symbols(ctx, oi);
                    mems[mi].loaded = 1;
                    changed = 1;
                }
            }
        }
    }
    return 0;
}

/* ---------------- Pattern matching & Linker Script ---------------- */

static int match_pat(const char *pat, const char *name) {
    if (*pat == '*') {
        pat++;
        while (*name) {
            if (match_pat(pat, name)) return 1;
            name++;
        }
        return match_pat(pat, name);
    }
    if (*pat == '\0') return *name == '\0';
    if (*pat == *name) return match_pat(pat + 1, name + 1);
    return 0;
}

static int find_or_add_osec(ld_ctx_t *ctx, const char *name, uint32_t sh_type, uint64_t sh_flags) {
    for (int i = 0; i < ctx->osec_count; i++) {
        if (strcmp(ctx->osecs[i].name, name) == 0) return i;
    }
    int idx = ctx->osec_count++;
    ld_osec_t *os = &ctx->osecs[idx];
    memset(os, 0, sizeof(*os));
    strncpy(os->name, name, sizeof(os->name) - 1);
    os->sh_type = sh_type;
    os->sh_flags = sh_flags;
    os->sh_align = 1;
    os->is_discard = (strcmp(name, "/DISCARD/") == 0);
    return idx;
}

static int add_isec_to_osec(ld_ctx_t *ctx, int isec_idx, int osec_idx) {
    ld_isec_t *is = &ctx->isecs[isec_idx];
    ld_osec_t *os = &ctx->osecs[osec_idx];
    if (is->osec_idx >= 0) return 0;
    is->osec_idx = osec_idx;
    if (os->is_discard) return 0;
    if (is->sh_align > os->sh_align) os->sh_align = is->sh_align;
    os->sh_flags |= is->sh_flags;
    if (is->sh_type != ONE_SHT_NOBITS) {
        os->sh_type = ONE_SHT_PROGBITS;
        os->is_nobits = 0;
    } else if (os->size == 0) {
        os->sh_type = ONE_SHT_NOBITS;
        os->is_nobits = 1;
    }
    uint64_t off = align_up(os->size, is->sh_align);
    is->osec_off = off;
    os->size = off + is->size;
    return 0;
}

/* Simple linker script expression evaluator. */
typedef struct { const char *p; } sc_p_t;
static void sc_ws(sc_p_t *sp) {
    for (;;) {
        while (*sp->p && isspace((unsigned char)*sp->p)) sp->p++;
        if (sp->p[0] == '/' && sp->p[1] == '*') {
            const char *end = strstr(sp->p + 2, "*/");
            sp->p = end ? (end + 2) : (sp->p + strlen(sp->p));
        } else break;
    }
}

static uint64_t eval_sc_expr(ld_ctx_t *ctx, sc_p_t *sp, uint64_t dot);
static uint64_t eval_sc_primary(ld_ctx_t *ctx, sc_p_t *sp, uint64_t dot) {
    sc_ws(sp);
    if (*sp->p == '(') {
        sp->p++;
        uint64_t v = eval_sc_expr(ctx, sp, dot);
        sc_ws(sp);
        if (*sp->p == ')') sp->p++;
        return v;
    }
    if (*sp->p == '.' && !isalnum((unsigned char)sp->p[1]) && sp->p[1] != '_') {
        sp->p++;
        return dot;
    }
    if (isdigit((unsigned char)*sp->p)) {
        char *end = NULL;
        uint64_t v = strtoull(sp->p, &end, 0);
        sp->p = end;
        return v;
    }
    if (isalpha((unsigned char)*sp->p) || *sp->p == '_' || *sp->p == '.') {
        char id[128]; size_t k = 0;
        while ((isalnum((unsigned char)*sp->p) || *sp->p == '_' || *sp->p == '.') && k < 127) {
            id[k++] = *sp->p++;
        }
        id[k] = '\0';
        sc_ws(sp);
        if (strcmp(id, "ALIGN") == 0 && *sp->p == '(') {
            sp->p++;
            uint64_t a = eval_sc_expr(ctx, sp, dot);
            sc_ws(sp); if (*sp->p == ')') sp->p++;
            return align_up(dot, a);
        }
        if ((strcmp(id, "ADDR") == 0 || strcmp(id, "SIZEOF") == 0) && *sp->p == '(') {
            sp->p++; sc_ws(sp);
            char sname[64]; size_t sk = 0;
            while ((isalnum((unsigned char)*sp->p) || *sp->p == '_' || *sp->p == '.') && sk < 63) {
                sname[sk++] = *sp->p++;
            }
            sname[sk] = '\0';
            sc_ws(sp); if (*sp->p == ')') sp->p++;
            for (int i = 0; i < ctx->osec_count; i++) {
                if (strcmp(ctx->osecs[i].name, sname) == 0) {
                    return (strcmp(id, "ADDR") == 0) ? ctx->osecs[i].vaddr : ctx->osecs[i].size;
                }
            }
            return 0;
        }
        for (int i = ctx->ssym_count - 1; i >= 0; i--) {
            if (strcmp(ctx->ssyms[i].name, id) == 0) return ctx->ssyms[i].val;
        }
        int gi = find_gsym(ctx, id);
        if (gi >= 0 && ctx->gsyms[gi].defined) return ctx->gsyms[gi].value;
        return 0;
    }
    return 0;
}

static uint64_t eval_sc_expr(ld_ctx_t *ctx, sc_p_t *sp, uint64_t dot) {
    uint64_t v = eval_sc_primary(ctx, sp, dot);
    for (;;) {
        sc_ws(sp);
        char op = *sp->p;
        if (op == '+' || op == '-') {
            sp->p++;
            uint64_t r = eval_sc_primary(ctx, sp, dot);
            v = (op == '+') ? (v + r) : (v - r);
        } else break;
    }
    return v;
}

static void record_script_sym(ld_ctx_t *ctx, const char *name, uint64_t val, int is_abs, int provide, int osec_idx) {
    if (provide) {
        int gi = find_gsym(ctx, name);
        if (gi >= 0 && ctx->gsyms[gi].defined) return;
    }
    for (int i = 0; i < ctx->ssym_count; i++) {
        if (strcmp(ctx->ssyms[i].name, name) == 0) {
            ctx->ssyms[i].val = val;
            ctx->ssyms[i].is_abs = is_abs;
            ctx->ssyms[i].osec_idx = osec_idx;
            return;
        }
    }
    if (ctx->ssym_count < MAX_SSYMS) {
        ld_ssym_t *ss = &ctx->ssyms[ctx->ssym_count++];
        strncpy(ss->name, name, sizeof(ss->name) - 1);
        ss->val = val;
        ss->is_abs = is_abs;
        ss->provide = provide;
        ss->osec_idx = osec_idx;
    }
}

static int apply_linker_script(ld_ctx_t *ctx, const char *script) {
    sc_p_t sp = {script};
    uint64_t dot = ctx->image_base;

    for (;;) {
        sc_ws(&sp);
        if (!*sp.p) break;
        if (strncmp(sp.p, "ENTRY", 5) == 0 && (sp.p[5] == '(' || isspace((unsigned char)sp.p[5]))) {
            sp.p += 5; sc_ws(&sp);
            if (*sp.p == '(') sp.p++;
            sc_ws(&sp);
            size_t k = 0;
            while (*sp.p && *sp.p != ')' && !isspace((unsigned char)*sp.p) && k < 127) ctx->entry_name[k++] = *sp.p++;
            ctx->entry_name[k] = '\0';
            sc_ws(&sp); if (*sp.p == ')') sp.p++;
            continue;
        }
        if (strncmp(sp.p, "SECTIONS", 8) == 0 && !isalnum((unsigned char)sp.p[8])) {
            sp.p += 8; sc_ws(&sp);
            if (*sp.p == '{') sp.p++;
            for (;;) {
                sc_ws(&sp);
                if (!*sp.p || *sp.p == '}') { if (*sp.p == '}') sp.p++; break; }
                if (strncmp(sp.p, "PROVIDE", 7) == 0 && (sp.p[7] == '(' || isspace((unsigned char)sp.p[7]))) {
                    sp.p += 7; sc_ws(&sp); if (*sp.p == '(') sp.p++;
                    sc_ws(&sp);
                    char sname[128]; size_t sk = 0;
                    while ((isalnum((unsigned char)*sp.p) || *sp.p == '_' || *sp.p == '.') && sk < 127) sname[sk++] = *sp.p++;
                    sname[sk] = '\0';
                    sc_ws(&sp); if (*sp.p == '=') sp.p++;
                    uint64_t val = eval_sc_expr(ctx, &sp, dot);
                    sc_ws(&sp); if (*sp.p == ')') sp.p++;
                    sc_ws(&sp); if (*sp.p == ';') sp.p++;
                    record_script_sym(ctx, sname, val, 0, 1, ctx->osec_count > 0 ? ctx->osec_count - 1 : -1);
                    continue;
                }
                char tok[128]; size_t tk = 0;
                while (*sp.p && !isspace((unsigned char)*sp.p) && *sp.p != '=' && *sp.p != ':' && *sp.p != '{' && tk < 127) {
                    tok[tk++] = *sp.p++;
                }
                tok[tk] = '\0';
                sc_ws(&sp);
                if (*sp.p == '=') {
                    sp.p++;
                    uint64_t val = eval_sc_expr(ctx, &sp, dot);
                    sc_ws(&sp); if (*sp.p == ';') sp.p++;
                    if (strcmp(tok, ".") == 0) {
                        dot = val;
                    } else {
                        record_script_sym(ctx, tok, val, 1, 0, -1);
                    }
                    continue;
                }
                /* Output section: name [vaddr] : [AT(lma)] { ... } */
                uint64_t sec_vaddr = dot;
                if (*sp.p != ':') {
                    sec_vaddr = eval_sc_expr(ctx, &sp, dot);
                    sc_ws(&sp);
                }
                if (*sp.p == ':') sp.p++;
                sc_ws(&sp);
                int oi = find_or_add_osec(ctx, tok, ONE_SHT_NOBITS, 0);
                ld_osec_t *os = &ctx->osecs[oi];
                os->vaddr = sec_vaddr;
                if (strncmp(sp.p, "AT", 2) == 0 && (sp.p[2] == '(' || isspace((unsigned char)sp.p[2]))) {
                    sp.p += 2; sc_ws(&sp); if (*sp.p == '(') sp.p++;
                    os->lma = eval_sc_expr(ctx, &sp, sec_vaddr);
                    os->has_explicit_lma = 1;
                    sc_ws(&sp); if (*sp.p == ')') sp.p++;
                    sc_ws(&sp);
                } else {
                    os->lma = sec_vaddr;
                }
                if (*sp.p == '{') sp.p++;
                for (;;) {
                    sc_ws(&sp);
                    if (!*sp.p || *sp.p == '}') { if (*sp.p == '}') sp.p++; break; }
                    /* Check symbol assignment inside section. */
                    const char *save = sp.p;
                    char id[128]; size_t ik = 0;
                    while ((isalnum((unsigned char)*sp.p) || *sp.p == '_' || *sp.p == '.') && ik < 127) id[ik++] = *sp.p++;
                    id[ik] = '\0';
                    sc_ws(&sp);
                    if (*sp.p == '=' && ik > 0) {
                        sp.p++;
                        uint64_t val = eval_sc_expr(ctx, &sp, os->vaddr + os->size);
                        sc_ws(&sp); if (*sp.p == ';') sp.p++;
                        record_script_sym(ctx, id, val, 0, 0, oi);
                        continue;
                    }
                    sp.p = save;
                    if (strncmp(sp.p, "KEEP", 4) == 0) {
                        sp.p += 4; sc_ws(&sp); if (*sp.p == '(') sp.p++;
                    }
                    /* Parse *(pat1 pat2 ...) */
                    if (*sp.p == '*') {
                        sp.p++; sc_ws(&sp);
                        if (*sp.p == '(') {
                            sp.p++;
                            char pats[MAX_PATS][64]; int np = 0;
                            while (*sp.p && *sp.p != ')' && np < MAX_PATS) {
                                sc_ws(&sp);
                                if (*sp.p == ')') break;
                                size_t pk = 0;
                                while (*sp.p && !isspace((unsigned char)*sp.p) && *sp.p != ')' && pk < 63) pats[np][pk++] = *sp.p++;
                                pats[np][pk] = '\0';
                                if (pk > 0) np++;
                            }
                            if (*sp.p == ')') sp.p++;
                            for (int pi = 0; pi < np; pi++) {
                                for (int ii = 0; ii < ctx->isec_count; ii++) {
                                    ld_isec_t *is = &ctx->isecs[ii];
                                    if (is->osec_idx >= 0) continue;
                                    if (is->sh_type != ONE_SHT_PROGBITS && is->sh_type != ONE_SHT_NOBITS &&
                                        is->sh_type != ONE_SHT_INIT_ARRAY && is->sh_type != ONE_SHT_FINI_ARRAY) continue;
                                    if (!os->is_discard && !(is->sh_flags & ONE_SHF_ALLOC)) continue;
                                    if (match_pat(pats[pi], is->name)) {
                                        add_isec_to_osec(ctx, ii, oi);
                                    }
                                }
                            }
                        }
                    }
                    sc_ws(&sp);
                    while (*sp.p == ')' || *sp.p == ';') { sp.p++; sc_ws(&sp); }
                }
                if (!os->is_discard) {
                    if (os->sh_align > 1) {
                        uint64_t aligned = align_up(os->vaddr, os->sh_align);
                        if (aligned != os->vaddr) {
                            uint64_t delta = aligned - os->vaddr;
                            os->vaddr = aligned;
                            os->lma += delta;
                            for (int si = 0; si < ctx->ssym_count; si++) {
                                if (ctx->ssyms[si].osec_idx == oi) ctx->ssyms[si].val += delta;
                            }
                        }
                    }
                    dot = os->vaddr + os->size;
                }
            }
            continue;
        }
        /* Top-level assignment: sym = expr; */
        char id[128]; size_t ik = 0;
        while ((isalnum((unsigned char)*sp.p) || *sp.p == '_' || *sp.p == '.') && ik < 127) id[ik++] = *sp.p++;
        id[ik] = '\0';
        sc_ws(&sp);
        if (*sp.p == '=') {
            sp.p++;
            uint64_t val = eval_sc_expr(ctx, &sp, dot);
            sc_ws(&sp); if (*sp.p == ';') sp.p++;
            record_script_sym(ctx, id, val, 1, 0, -1);
            continue;
        }
        if (*sp.p) sp.p++;
    }
    return 0;
}

static void apply_default_layout(ld_ctx_t *ctx) {
    int ro_idx = find_or_add_osec(ctx, ".rodata", ONE_SHT_PROGBITS, ONE_SHF_ALLOC);
    int tx_idx = find_or_add_osec(ctx, ".text", ONE_SHT_PROGBITS, ONE_SHF_ALLOC | ONE_SHF_EXECINSTR);
    int da_idx = find_or_add_osec(ctx, ".data", ONE_SHT_PROGBITS, ONE_SHF_ALLOC | ONE_SHF_WRITE);
    int bs_idx = find_or_add_osec(ctx, ".bss", ONE_SHT_NOBITS, ONE_SHF_ALLOC | ONE_SHF_WRITE);

    for (int i = 0; i < ctx->isec_count; i++) {
        ld_isec_t *is = &ctx->isecs[i];
        if (!(is->sh_flags & ONE_SHF_ALLOC)) continue;
        if (is->sh_flags & ONE_SHF_EXECINSTR) add_isec_to_osec(ctx, i, tx_idx);
        else if (is->sh_type == ONE_SHT_NOBITS) add_isec_to_osec(ctx, i, bs_idx);
        else if (is->sh_flags & ONE_SHF_WRITE) add_isec_to_osec(ctx, i, da_idx);
        else add_isec_to_osec(ctx, i, ro_idx);
    }

    uint64_t vaddr = ctx->image_base;
    /* Reserve space for ELF header + program headers at start of first segment. */
    uint64_t hdr_pad = 0x1000;
    vaddr += hdr_pad;
    int order[4] = {ro_idx, tx_idx, da_idx, bs_idx};
    for (int k = 0; k < 4; k++) {
        ld_osec_t *os = &ctx->osecs[order[k]];
        if (os->size == 0) continue;
        if (k > 0 && order[k] != bs_idx) {
            vaddr = align_up(vaddr, ctx->page_size);
        } else {
            vaddr = align_up(vaddr, os->sh_align);
        }
        os->vaddr = vaddr;
        os->lma = vaddr;
        vaddr += os->size;
    }
}

static void apply_reloc(ld_ctx_t *ctx, uint8_t *loc, uint32_t r_type, uint64_t S, int64_t A, uint64_t P) {
    uint64_t val = S + (uint64_t)A;
    int64_t sval = (int64_t)val;
    int64_t prel = (int64_t)(val - P);
    switch (r_type) {
    case 0: break;
    case 257: wr64(loc, val); break;                                /* ABS64 */
    case 258: wr32(loc, (uint32_t)val); break;                      /* ABS32 */
    case 260: wr64(loc, (uint64_t)prel); break;                     /* PREL64 */
    case 261: wr32(loc, (uint32_t)prel); break;                     /* PREL32 */
    case 263: case 264: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFE0001Fu) | (uint32_t)(((val >> 0) & 0xFFFFu) << 5)); break; }
    case 265: case 266: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFE0001Fu) | (uint32_t)(((val >> 16) & 0xFFFFu) << 5)); break; }
    case 267: case 268: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFE0001Fu) | (uint32_t)(((val >> 32) & 0xFFFFu) << 5)); break; }
    case 269: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFE0001Fu) | (uint32_t)(((val >> 48) & 0xFFFFu) << 5)); break; }
    case 273: { /* LD_PREL_LO19 */
        uint32_t insn = rd32(loc);
        wr32(loc, (insn & 0xFF00001Fu) | (((uint32_t)(prel >> 2) & 0x7FFFFu) << 5));
        break;
    }
    case 274: { /* ADR_PREL_LO21 */
        uint32_t insn = rd32(loc);
        uint32_t immlo = (uint32_t)prel & 3u;
        uint32_t immhi = ((uint32_t)prel >> 2) & 0x7FFFFu;
        wr32(loc, (insn & 0x9F00001Fu) | (immlo << 29) | (immhi << 5));
        break;
    }
    case 275: case 276: { /* ADR_PREL_PG_HI21 */
        int64_t pg = ((int64_t)(val & ~0xFFFULL) - (int64_t)(P & ~0xFFFULL)) >> 12;
        uint32_t insn = rd32(loc);
        uint32_t immlo = (uint32_t)pg & 3u;
        uint32_t immhi = ((uint32_t)pg >> 2) & 0x7FFFFu;
        wr32(loc, (insn & 0x9F00001Fu) | (immlo << 29) | (immhi << 5));
        break;
    }
    case 277: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFC003FFu) | (uint32_t)(((val >> 0) & 0xFFFu) << 10)); break; }
    case 278: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFC003FFu) | (uint32_t)(((val >> 0) & 0xFFFu) << 10)); break; }
    case 284: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFC003FFu) | (uint32_t)(((val >> 1) & 0x7FFu) << 10)); break; }
    case 285: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFC003FFu) | (uint32_t)(((val >> 2) & 0x3FFu) << 10)); break; }
    case 286: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFC003FFu) | (uint32_t)(((val >> 3) & 0x1FFu) << 10)); break; }
    case 299: { uint32_t insn = rd32(loc); wr32(loc, (insn & 0xFFC003FFu) | (uint32_t)(((val >> 4) & 0xFFu) << 10)); break; }
    case 279: { /* TSTBR14 */
        uint32_t insn = rd32(loc);
        wr32(loc, (insn & 0xFFF8001Fu) | (((uint32_t)(prel >> 2) & 0x3FFFu) << 5));
        break;
    }
    case 280: { /* CONDBR19 */
        uint32_t insn = rd32(loc);
        wr32(loc, (insn & 0xFF00001Fu) | (((uint32_t)(prel >> 2) & 0x7FFFFu) << 5));
        break;
    }
    case 282: case 283: { /* JUMP26 / CALL26 */
        if (prel < -(1LL << 27) || prel >= (1LL << 27)) {
            fprintf(stderr, "one-ld: error: relocation R_AARCH64_CALL26/JUMP26 out of range\n");
            ctx->errors++;
            break;
        }
        uint32_t insn = rd32(loc);
        wr32(loc, (insn & 0xFC000000u) | (((uint32_t)(prel >> 2)) & 0x03FFFFFFu));
        break;
    }
    default:
        fprintf(stderr, "one-ld: error: unsupported relocation type %u\n", r_type);
        ctx->errors++;
        break;
    }
    (void)sval;
}

int main(int argc, char **argv) {
    ld_ctx_t *ctx = (ld_ctx_t *)calloc(1, sizeof(*ctx));
    ctx->image_base = 0x400000ULL;
    ctx->page_size = 0x10000ULL;
    strcpy(ctx->entry_name, "_start");

    const char *out_path = "a.out";
    const char *script_path = NULL;
    const char *inputs[MAX_OBJS];
    int ninputs = 0;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--version") == 0) {
            puts("one-ld version 0.1.0");
            free(ctx);
            return 0;
        } else if (strcmp(arg, "-static") == 0 || strcmp(arg, "-r") == 0) {
            /* accepted */
        } else if (strcmp(arg, "-e") == 0 && i + 1 < argc) {
            strncpy(ctx->entry_name, argv[++i], sizeof(ctx->entry_name) - 1);
        } else if (strncmp(arg, "--image-base=", 13) == 0) {
            ctx->image_base = strtoull(arg + 13, NULL, 0);
        } else if (strcmp(arg, "-T") == 0 && i + 1 < argc) {
            script_path = argv[++i];
        } else if (strcmp(arg, "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (strcmp(arg, "-z") == 0 && i + 1 < argc) {
            const char *zv = argv[++i];
            if (strncmp(zv, "max-page-size=", 14) == 0) ctx->page_size = strtoull(zv + 14, NULL, 0);
        } else if (arg[0] == '-') {
            fprintf(stderr, "one-ld: error: unknown option '%s'\n", arg);
            free(ctx);
            return 1;
        } else if (ninputs < MAX_OBJS) {
            inputs[ninputs++] = arg;
        }
    }

    /* Load objects and archives. */
    for (int i = 0; i < ninputs; i++) {
        size_t sz = 0;
        uint8_t *buf = read_entire_file(inputs[i], &sz);
        if (!buf) {
            fprintf(stderr, "one-ld: error: cannot open '%s'\n", inputs[i]);
            return 1;
        }
        if (sz >= 8 && memcmp(buf, "!<arch>\n", 8) == 0) {
            load_archive(ctx, inputs[i], buf, sz);
        } else {
            int oi = -1;
            if (parse_obj_mem(ctx, inputs[i], buf, sz, &oi) != 0) {
                fprintf(stderr, "one-ld: error: invalid ELF64 object '%s'\n", inputs[i]);
                free(buf);
                return 1;
            }
            add_obj_symbols(ctx, oi);
        }
        free(buf);
    }

    if (ctx->errors > 0) return 1;

    /* Layout output sections. */
    if (script_path) {
        size_t ssz = 0;
        char *sc = (char *)read_entire_file(script_path, &ssz);
        if (!sc) { fprintf(stderr, "one-ld: error: cannot open script '%s'\n", script_path); return 1; }
        apply_linker_script(ctx, sc);
        free(sc);
    } else {
        apply_default_layout(ctx);
    }

    /* Add script symbols into gsyms. */
    for (int i = 0; i < ctx->ssym_count; i++) {
        const ld_ssym_t *ss = &ctx->ssyms[i];
        int gi = find_or_add_gsym(ctx, ss->name);
        if (!ss->provide || !ctx->gsyms[gi].defined) {
            ctx->gsyms[gi].defined = 1;
            ctx->gsyms[gi].is_abs = ss->is_abs;
            ctx->gsyms[gi].value = ss->val;
            ctx->gsyms[gi].osec_idx = ss->osec_idx;
            ctx->gsyms[gi].isec_idx = -1;
        }
    }

    /* Assign final vaddrs to input sections. */
    for (int i = 0; i < ctx->isec_count; i++) {
        ld_isec_t *is = &ctx->isecs[i];
        if (is->osec_idx >= 0 && !ctx->osecs[is->osec_idx].is_discard) {
            is->vaddr = ctx->osecs[is->osec_idx].vaddr + is->osec_off;
        }
    }

    /* Resolve final addresses of global symbols. */
    for (int i = 0; i < ctx->gsym_count; i++) {
        ld_gsym_t *g = &ctx->gsyms[i];
        if (g->defined && !g->is_abs && g->isec_idx >= 0) {
            g->value = ctx->isecs[g->isec_idx].vaddr + g->sym_off;
            g->osec_idx = ctx->isecs[g->isec_idx].osec_idx;
        }
    }

    /* Check undefined symbols (weak undefined resolve to 0). */
    for (int i = 0; i < ctx->gsym_count; i++) {
        if (!ctx->gsyms[i].defined) {
            if (ctx->gsyms[i].weak) {
                ctx->gsyms[i].value = 0;
                continue;
            }
            fprintf(stderr, "one-ld: error: undefined symbol: %s\n", ctx->gsyms[i].name);
            ctx->errors++;
        }
    }
    if (ctx->errors > 0) return 1;

    /* Copy input section bytes into output sections. */
    for (int i = 0; i < ctx->osec_count; i++) {
        ld_osec_t *os = &ctx->osecs[i];
        if (os->is_discard || os->is_nobits || os->size == 0) continue;
        os->data = (uint8_t *)calloc(1, (size_t)os->size);
    }
    for (int i = 0; i < ctx->isec_count; i++) {
        ld_isec_t *is = &ctx->isecs[i];
        if (is->osec_idx < 0 || ctx->osecs[is->osec_idx].is_discard || !is->data || is->size == 0) continue;
        memcpy(ctx->osecs[is->osec_idx].data + is->osec_off, is->data, (size_t)is->size);
    }

    /* Apply all relocations. */
    for (int oi = 0; oi < ctx->obj_count; oi++) {
        const ld_obj_t *o = &ctx->objs[oi];
        for (uint16_t si = 0; si < o->ehdr.e_shnum; si++) {
            const one_elf64_shdr_t *sh = &o->shdrs[si];
            if (sh->sh_type != ONE_SHT_RELA) continue;
            int target_isec = o->isec_base + (int)sh->sh_info;
            int target_osec = ctx->isecs[target_isec].osec_idx;
            if (target_osec < 0 || ctx->osecs[target_osec].is_discard || !ctx->osecs[target_osec].data) continue;
            const one_elf64_shdr_t *sym_sh = &o->shdrs[sh->sh_link];
            size_t nr = (size_t)(sh->sh_size / sh->sh_entsize);
            for (size_t r = 0; r < nr; r++) {
                const uint8_t *rp = o->data + sh->sh_offset + r * sh->sh_entsize;
                uint64_t r_off = rd64(rp + 0);
                uint64_t r_info = rd64(rp + 8);
                int64_t r_add = (int64_t)rd64(rp + 16);
                uint32_t sym_idx = ONE_ELF64_R_SYM(r_info);
                uint32_t r_type = ONE_ELF64_R_TYPE(r_info);
                const uint8_t *sp = o->data + sym_sh->sh_offset + (uint64_t)sym_idx * sym_sh->sh_entsize;
                uint32_t st_name = rd32(sp + 0);
                uint8_t st_info = sp[4];
                uint16_t st_shndx = rd16(sp + 6);
                uint64_t st_val = rd64(sp + 8);
                uint64_t S = 0;
                if (ONE_ELF64_ST_BIND(st_info) == ONE_STB_LOCAL) {
                    S = ctx->isecs[o->isec_base + (int)st_shndx].vaddr + st_val;
                } else {
                    const char *sname = obj_str(o, st_name);
                    int gi = find_gsym(ctx, sname);
                    S = (gi >= 0) ? ctx->gsyms[gi].value : 0;
                }
                uint64_t P = ctx->isecs[target_isec].vaddr + r_off;
                uint8_t *loc = ctx->osecs[target_osec].data + ctx->isecs[target_isec].osec_off + r_off;
                apply_reloc(ctx, loc, r_type, S, r_add, P);
            }
        }
    }
    if (ctx->errors > 0) return 1;

    /* Determine entry point. */
    uint64_t entry = ctx->image_base;
    int egi = find_gsym(ctx, ctx->entry_name);
    if (egi >= 0 && ctx->gsyms[egi].defined) entry = ctx->gsyms[egi].value;

    /* Count non-empty, non-discard output sections (each gets a PT_LOAD). */
    int live_idx[MAX_OSECS];
    int nlive = 0;
    for (int i = 0; i < ctx->osec_count; i++) {
        if (!ctx->osecs[i].is_discard && ctx->osecs[i].size > 0) live_idx[nlive++] = i;
    }

    /* Lay out file offsets. */
    uint64_t off = align_up(64 + (uint64_t)nlive * 56, 4096);
    for (int k = 0; k < nlive; k++) {
        ld_osec_t *os = &ctx->osecs[live_idx[k]];
        if (!os->is_nobits) {
            off = align_up(off, os->sh_align);
            os->file_off = off;
            off += os->size;
        } else {
            os->file_off = off;
        }
    }

    /* Build .symtab + .strtab + .shstrtab. */
    char shstr[4096]; size_t shstr_len = 1; shstr[0] = '\0';
    char strtab[32768]; size_t str_len = 1; strtab[0] = '\0';
    int elf_sh = 1;
    uint32_t sh_name_off[MAX_OSECS];
    for (int k = 0; k < nlive; k++) {
        ld_osec_t *os = &ctx->osecs[live_idx[k]];
        os->elf_sh_idx = elf_sh++;
        sh_name_off[k] = (uint32_t)shstr_len;
        size_t l = strlen(os->name) + 1;
        memcpy(shstr + shstr_len, os->name, l); shstr_len += l;
    }
    int symtab_sh = elf_sh++;
    int strtab_sh = elf_sh++;
    int shstr_sh = elf_sh++;
    uint32_t n_symtab = (uint32_t)shstr_len; strcpy(shstr + shstr_len, ".symtab"); shstr_len += 8;
    uint32_t n_strtab = (uint32_t)shstr_len; strcpy(shstr + shstr_len, ".strtab"); shstr_len += 8;
    uint32_t n_shstr  = (uint32_t)shstr_len; strcpy(shstr + shstr_len, ".shstrtab"); shstr_len += 10;

    uint8_t symbuf[MAX_GSYMS * 24];
    memset(symbuf, 0, sizeof(symbuf));
    int nsyms = 1;
    for (int i = 0; i < ctx->gsym_count; i++) {
        const ld_gsym_t *g = &ctx->gsyms[i];
        if (!g->defined) continue;
        uint8_t *p = symbuf + (size_t)nsyms * 24;
        uint32_t no = (uint32_t)str_len;
        size_t l = strlen(g->name) + 1;
        memcpy(strtab + str_len, g->name, l); str_len += l;
        uint8_t info = (uint8_t)(((g->weak ? ONE_STB_WEAK : ONE_STB_GLOBAL) << 4) | (g->type & 0xFu));
        uint16_t shndx = g->is_abs ? ONE_SHN_ABS : (g->osec_idx >= 0 ? (uint16_t)ctx->osecs[g->osec_idx].elf_sh_idx : ONE_SHN_ABS);
        memcpy(p + 0, &no, 4);
        p[4] = info;
        memcpy(p + 6, &shndx, 2);
        memcpy(p + 8, &g->value, 8);
        memcpy(p + 16, &g->size, 8);
        nsyms++;
    }

    off = align_up(off, 8);
    uint64_t symtab_off = off; off += (uint64_t)nsyms * 24;
    uint64_t strtab_off = off; off += str_len;
    uint64_t shstr_off = off;  off += shstr_len;
    off = align_up(off, 8);
    uint64_t shoff = off;

    FILE *fp = fopen(out_path, "wb");
    if (!fp) { fprintf(stderr, "one-ld: error: cannot create '%s'\n", out_path); return 1; }

    /* ELF64 header. */
    uint8_t ehdr[64];
    memset(ehdr, 0, sizeof(ehdr));
    ehdr[0] = 0x7f; ehdr[1] = 'E'; ehdr[2] = 'L'; ehdr[3] = 'F';
    ehdr[4] = ONE_ELFCLASS64; ehdr[5] = ONE_ELFDATA2LSB; ehdr[6] = 1;
    uint16_t e_type = ONE_ET_EXEC, e_mach = ONE_EM_AARCH64, e_ehsz = 64, e_phent = 56, e_phn = (uint16_t)nlive;
    uint16_t e_shent = 64, e_shn = (uint16_t)elf_sh, e_shstr = (uint16_t)shstr_sh;
    uint32_t e_ver = 1;
    uint64_t e_phoff = 64;
    memcpy(ehdr + 16, &e_type, 2);
    memcpy(ehdr + 18, &e_mach, 2);
    memcpy(ehdr + 20, &e_ver, 4);
    memcpy(ehdr + 24, &entry, 8);
    memcpy(ehdr + 32, &e_phoff, 8);
    memcpy(ehdr + 40, &shoff, 8);
    memcpy(ehdr + 52, &e_ehsz, 2);
    memcpy(ehdr + 54, &e_phent, 2);
    memcpy(ehdr + 56, &e_phn, 2);
    memcpy(ehdr + 58, &e_shent, 2);
    memcpy(ehdr + 60, &e_shn, 2);
    memcpy(ehdr + 62, &e_shstr, 2);
    fwrite(ehdr, 1, 64, fp);

    /* Program headers. */
    for (int k = 0; k < nlive; k++) {
        const ld_osec_t *os = &ctx->osecs[live_idx[k]];
        uint8_t ph[56];
        memset(ph, 0, sizeof(ph));
        uint32_t ptype = ONE_PT_LOAD;
        uint32_t pflags = ONE_PF_R | ((os->sh_flags & ONE_SHF_WRITE) ? ONE_PF_W : 0u) |
                                     ((os->sh_flags & ONE_SHF_EXECINSTR) ? ONE_PF_X : 0u);
        uint64_t filesz = os->is_nobits ? 0 : os->size;
        uint64_t palign = 0x1000;
        memcpy(ph + 0, &ptype, 4);
        memcpy(ph + 4, &pflags, 4);
        memcpy(ph + 8, &os->file_off, 8);
        memcpy(ph + 16, &os->vaddr, 8);
        memcpy(ph + 24, &os->lma, 8);
        memcpy(ph + 32, &filesz, 8);
        memcpy(ph + 40, &os->size, 8);
        memcpy(ph + 48, &palign, 8);
        fwrite(ph, 1, 56, fp);
    }

    /* Section contents. */
    uint64_t cur = 64 + (uint64_t)nlive * 56;
    for (int k = 0; k < nlive; k++) {
        const ld_osec_t *os = &ctx->osecs[live_idx[k]];
        if (os->is_nobits) continue;
        while (cur < os->file_off) { fputc(0, fp); cur++; }
        fwrite(os->data, 1, (size_t)os->size, fp);
        cur += os->size;
    }

    while (cur < symtab_off) { fputc(0, fp); cur++; }
    fwrite(symbuf, 1, (size_t)nsyms * 24, fp); cur += (uint64_t)nsyms * 24;
    fwrite(strtab, 1, str_len, fp); cur += str_len;
    fwrite(shstr, 1, shstr_len, fp); cur += shstr_len;
    while (cur < shoff) { fputc(0, fp); cur++; }

    /* Section headers. */
    uint8_t sh[64];
    memset(sh, 0, sizeof(sh));
    fwrite(sh, 1, 64, fp);
    for (int k = 0; k < nlive; k++) {
        const ld_osec_t *os = &ctx->osecs[live_idx[k]];
        memset(sh, 0, sizeof(sh));
        uint32_t st = os->is_nobits ? ONE_SHT_NOBITS : ONE_SHT_PROGBITS;
        memcpy(sh + 0, &sh_name_off[k], 4);
        memcpy(sh + 4, &st, 4);
        memcpy(sh + 8, &os->sh_flags, 8);
        memcpy(sh + 16, &os->vaddr, 8);
        memcpy(sh + 24, &os->file_off, 8);
        memcpy(sh + 32, &os->size, 8);
        memcpy(sh + 48, &os->sh_align, 8);
        fwrite(sh, 1, 64, fp);
    }
    /* .symtab */
    memset(sh, 0, sizeof(sh));
    uint32_t sy_t = ONE_SHT_SYMTAB, sy_lk = (uint32_t)strtab_sh, sy_info = 1;
    uint64_t sy_sz = (uint64_t)nsyms * 24, sy_al = 8, sy_ent = 24;
    memcpy(sh + 0, &n_symtab, 4); memcpy(sh + 4, &sy_t, 4); memcpy(sh + 24, &symtab_off, 8);
    memcpy(sh + 32, &sy_sz, 8); memcpy(sh + 40, &sy_lk, 4); memcpy(sh + 44, &sy_info, 4);
    memcpy(sh + 48, &sy_al, 8); memcpy(sh + 56, &sy_ent, 8);
    fwrite(sh, 1, 64, fp);
    /* .strtab */
    memset(sh, 0, sizeof(sh));
    uint32_t st_t = ONE_SHT_STRTAB; uint64_t st_sz = str_len, st_al = 1;
    memcpy(sh + 0, &n_strtab, 4); memcpy(sh + 4, &st_t, 4); memcpy(sh + 24, &strtab_off, 8);
    memcpy(sh + 32, &st_sz, 8); memcpy(sh + 48, &st_al, 8);
    fwrite(sh, 1, 64, fp);
    /* .shstrtab */
    memset(sh, 0, sizeof(sh));
    uint64_t shs_sz = shstr_len;
    memcpy(sh + 0, &n_shstr, 4); memcpy(sh + 4, &st_t, 4); memcpy(sh + 24, &shstr_off, 8);
    memcpy(sh + 32, &shs_sz, 8); memcpy(sh + 48, &st_al, 8);
    fwrite(sh, 1, 64, fp);

    (void)symtab_sh;
    fclose(fp);
    free(ctx);
    return 0;
}
