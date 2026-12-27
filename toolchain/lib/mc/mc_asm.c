#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_elf.h"
#include "one_mc.h"

#define MAX_SECS    64
#define MAX_SYMS    2048
#define MAX_FIXUPS  4096
#define MAX_NUMLBL  4096
#define MAX_EQU     512

typedef struct {
    char name[64];
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_align;
    uint8_t *data;
    size_t size;
    size_t cap;
    size_t nobits_size;
    int elf_idx;
    int sym_idx; /* ELF symtab index for section symbol */
} mc_sec_t;

typedef struct {
    char name[128];
    int sec_idx;      /* -1 if undefined */
    uint64_t value;
    uint64_t size;
    uint8_t bind;     /* ONE_STB_* */
    uint8_t type;     /* ONE_STT_* */
    int defined;
    int is_local_dot;
} mc_sym_t;

typedef struct {
    int sec_idx;
    uint64_t offset;
    uint32_t r_type;
    mc_expr_t expr;
    int is_data;
    int data_size; /* 2, 4, 8 */
} mc_sec_fixup_t;

typedef struct {
    int num;
    int sec_idx;
    uint64_t offset;
} mc_numlbl_t;

typedef struct {
    char name[128];
    int64_t val;
    int sec_idx; /* -1 if absolute */
} mc_equ_t;

typedef struct {
    mc_sec_t secs[MAX_SECS];
    int sec_count;
    int cur_sec;
    mc_sym_t syms[MAX_SYMS];
    int sym_count;
    mc_sec_fixup_t fixups[MAX_FIXUPS];
    int fixup_count;
    mc_numlbl_t numlbls[MAX_NUMLBL];
    int numlbl_count;
    mc_equ_t equs[MAX_EQU];
    int equ_count;
    int errors;
} mc_state_t;

static int asm_err(mc_state_t *st, const char *file, int line, const char *msg) {
    st->errors++;
    fprintf(stderr, "%s:%d:1: error: %s\n", file ? file : "<stdin>", line, msg);
    return -1;
}

static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}

static int find_or_add_sec(mc_state_t *st, const char *name, uint32_t type, uint64_t flags, uint64_t align) {
    for (int i = 0; i < st->sec_count; i++) {
        if (strcmp(st->secs[i].name, name) == 0) return i;
    }
    if (st->sec_count >= MAX_SECS) return -1;
    int idx = st->sec_count++;
    mc_sec_t *s = &st->secs[idx];
    memset(s, 0, sizeof(*s));
    strncpy(s->name, name, sizeof(s->name) - 1);
    s->sh_type = type;
    s->sh_flags = flags;
    s->sh_align = align ? align : 1;
    return idx;
}

static void sec_reserve(mc_sec_t *s, size_t extra) {
    if (s->sh_type == ONE_SHT_NOBITS) return;
    if (s->size + extra > s->cap) {
        size_t ncap = s->cap ? s->cap * 2 : 256;
        while (ncap < s->size + extra) ncap *= 2;
        s->data = (uint8_t *)realloc(s->data, ncap);
        s->cap = ncap;
    }
}

static size_t sec_pos(const mc_sec_t *s) {
    return (s->sh_type == ONE_SHT_NOBITS) ? s->nobits_size : s->size;
}

static void sec_emit_byte(mc_sec_t *s, uint8_t b) {
    if (s->sh_type == ONE_SHT_NOBITS) { s->nobits_size++; return; }
    sec_reserve(s, 1);
    s->data[s->size++] = b;
}

static void sec_emit_le(mc_sec_t *s, uint64_t val, int bytes) {
    if (s->sh_type == ONE_SHT_NOBITS) { s->nobits_size += (size_t)bytes; return; }
    sec_reserve(s, (size_t)bytes);
    for (int i = 0; i < bytes; i++) s->data[s->size++] = (uint8_t)(val >> (i * 8));
}

static void sec_align(mc_sec_t *s, size_t align, uint8_t fill) {
    if (align <= 1) return;
    if (align > s->sh_align) s->sh_align = align;
    size_t pos = sec_pos(s);
    size_t pad = (align - (pos & (align - 1))) & (align - 1);
    if (s->sh_type == ONE_SHT_NOBITS) {
        s->nobits_size += pad;
    } else if (pad > 0) {
        if ((s->sh_flags & ONE_SHF_EXECINSTR) && fill == 0 && (pad % 4) == 0) {
            for (size_t i = 0; i < pad; i += 4) sec_emit_le(s, 0xD503201Fu, 4);
        } else {
            for (size_t i = 0; i < pad; i++) sec_emit_byte(s, fill);
        }
    }
}

static int find_sym(const mc_state_t *st, const char *name) {
    for (int i = 0; i < st->sym_count; i++) {
        if (strcmp(st->syms[i].name, name) == 0) return i;
    }
    return -1;
}

static int find_or_add_sym(mc_state_t *st, const char *name) {
    int idx = find_sym(st, name);
    if (idx >= 0) return idx;
    if (st->sym_count >= MAX_SYMS) return -1;
    idx = st->sym_count++;
    memset(&st->syms[idx], 0, sizeof(st->syms[idx]));
    strncpy(st->syms[idx].name, name, sizeof(st->syms[idx].name) - 1);
    st->syms[idx].sec_idx = -1;
    st->syms[idx].bind = ONE_STB_LOCAL;
    st->syms[idx].type = ONE_STT_NOTYPE;
    return idx;
}

static int find_equ(const mc_state_t *st, const char *name) {
    for (int i = 0; i < st->equ_count; i++) {
        if (strcmp(st->equs[i].name, name) == 0) return i;
    }
    return -1;
}

/* Evaluate a data expression (supports constants, ., .equ, and `sym1 - sym2` in same section). */
static int eval_data_expr(const mc_state_t *st, const char *s, int cur_sec, int64_t *val_out, mc_expr_t *sym_out) {
    char buf[256];
    strncpy(buf, s, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char *p = trim(buf);
    memset(sym_out, 0, sizeof(*sym_out));

    /* Special case: . - sym */
    if (p[0] == '.' && (p[1] == ' ' || p[1] == '-' || p[1] == '\0')) {
        size_t cur = sec_pos(&st->secs[cur_sec]);
        char *q = p + 1;
        while (*q && isspace((unsigned char)*q)) q++;
        if (*q == '\0') { *val_out = (int64_t)cur; return 0; }
        if (*q == '-') {
            q = trim(q + 1);
            int si = find_sym(st, q);
            if (si >= 0 && st->syms[si].defined && st->syms[si].sec_idx == cur_sec) {
                *val_out = (int64_t)cur - (int64_t)st->syms[si].value;
                return 0;
            }
        }
    }

    /* Special case: sym - sym [+ const] */
    char *minus = strchr(p, '-');
    if (minus && minus != p) {
        char lhs[128], rhs[128];
        size_t ll = (size_t)(minus - p);
        if (ll < sizeof(lhs)) {
            memcpy(lhs, p, ll); lhs[ll] = '\0';
            strncpy(rhs, minus + 1, sizeof(rhs) - 1); rhs[sizeof(rhs) - 1] = '\0';
            char *l = trim(lhs), *r = trim(rhs);
            char *plus = strchr(r, '+');
            int64_t extra = 0;
            if (plus) {
                *plus = '\0';
                r = trim(r);
                mc_expr_t pe;
                if (mc_parse_expr(plus + 1, &pe) == 0 && pe.is_const) extra = pe.val;
            }
            int sl = find_sym(st, l), sr = find_sym(st, r);
            if (sl >= 0 && sr >= 0 && st->syms[sl].defined && st->syms[sr].defined &&
                st->syms[sl].sec_idx == st->syms[sr].sec_idx) {
                *val_out = (int64_t)st->syms[sl].value - (int64_t)st->syms[sr].value + extra;
                return 0;
            }
        }
    }

    /* Check .equ / .set */
    int ei = find_equ(st, p);
    if (ei >= 0) {
        *val_out = st->equs[ei].val;
        return 0;
    }

    mc_expr_t e;
    if (mc_parse_expr(p, &e) == 0) {
        if (e.is_const) {
            *val_out = e.val;
            return 0;
        }
        *sym_out = e;
        *val_out = 0;
        return 1; /* needs relocation */
    }
    return -1;
}

static int parse_str_lit(const char *s, uint8_t *out, size_t max_out, size_t *len_out) {
    while (*s && isspace((unsigned char)*s)) s++;
    if (*s != '"') return -1;
    s++;
    size_t k = 0;
    while (*s && *s != '"') {
        uint8_t ch = 0;
        if (*s == '\\' && s[1]) {
            s++;
            switch (*s) {
            case 'n': ch = '\n'; break;
            case 't': ch = '\t'; break;
            case 'r': ch = '\r'; break;
            case '0': ch = '\0'; break;
            case '\\': ch = '\\'; break;
            case '"': ch = '"'; break;
            default: ch = (uint8_t)*s; break;
            }
            s++;
        } else {
            ch = (uint8_t)*s++;
        }
        if (k < max_out) out[k++] = ch;
    }
    if (*s != '"') return -1;
    *len_out = k;
    return 0;
}

static void strip_comment(char *line) {
    int in_str = 0;
    for (char *p = line; *p; p++) {
        if (*p == '\\' && in_str && p[1]) { p++; continue; }
        if (*p == '"') in_str = !in_str;
        else if (!in_str && p[0] == '/' && p[1] == '/') { *p = '\0'; return; }
        else if (!in_str && p[0] == '/' && p[1] == '*') {
            char *end = strstr(p + 2, "*/");
            if (end) { memset(p, ' ', (size_t)(end + 2 - p)); p = end + 1; }
            else { *p = '\0'; return; }
        }
    }
}

static int split_csv(char *s, char *out[], int max_out) {
    int cnt = 0;
    char *p = trim(s);
    if (!*p) return 0;
    int in_str = 0;
    char *start = p;
    for (; *p; p++) {
        if (*p == '\\' && in_str && p[1]) { p++; continue; }
        if (*p == '"') in_str = !in_str;
        else if (!in_str && *p == ',') {
            *p = '\0';
            if (cnt < max_out) out[cnt++] = trim(start);
            start = p + 1;
        }
    }
    if (cnt < max_out) out[cnt++] = trim(start);
    return cnt;
}

static int resolve_numlbl(const mc_state_t *st, int sec_idx, uint64_t off, int num, int fwd, uint64_t *target) {
    if (!fwd) {
        int found = 0;
        for (int i = 0; i < st->numlbl_count; i++) {
            const mc_numlbl_t *l = &st->numlbls[i];
            if (l->sec_idx == sec_idx && l->num == num && l->offset <= off) {
                *target = l->offset;
                found = 1;
            }
        }
        return found ? 0 : -1;
    } else {
        for (int i = 0; i < st->numlbl_count; i++) {
            const mc_numlbl_t *l = &st->numlbls[i];
            if (l->sec_idx == sec_idx && l->num == num && l->offset > off) {
                *target = l->offset;
                return 0;
            }
        }
        return -1;
    }
}

static int find_elf_sym_idx(const mc_state_t *st, const int *sym_order, const int *sym_is_sec,
                            int total_syms, const char *name) {
    for (int i = 1; i < total_syms; i++) {
        if (!sym_is_sec[i] && strcmp(st->syms[sym_order[i]].name, name) == 0) return i;
    }
    return 0;
}

static int write_elf64(const mc_state_t *st, const char *out_path) {
    /* Build string tables and symbol table (locals first, then globals/weaks). */
    char shstrtab[4096]; size_t shstr_len = 1; shstrtab[0] = '\0';
    char strtab[32768];  size_t str_len = 1;   strtab[0] = '\0';

    int local_count = 1; /* index 0 is STN_UNDEF */
    int sym_order[MAX_SYMS + MAX_SECS];
    int sym_is_sec[MAX_SYMS + MAX_SECS];
    int total_syms = 1;
    sym_order[0] = -1; sym_is_sec[0] = 0;

    /* Add local symbols (non-temporary .L symbols excluded). */
    for (int i = 0; i < st->sym_count; i++) {
        if (st->syms[i].bind == ONE_STB_LOCAL && st->syms[i].defined && strncmp(st->syms[i].name, ".L", 2) != 0) {
            sym_order[total_syms] = i; sym_is_sec[total_syms] = 0;
            total_syms++; local_count++;
        }
    }
    /* Add section symbols. */
    for (int i = 0; i < st->sec_count; i++) {
        ((mc_state_t *)st)->secs[i].sym_idx = total_syms;
        sym_order[total_syms] = i; sym_is_sec[total_syms] = 1;
        total_syms++; local_count++;
    }
    /* Add global/weak/undefined symbols. */
    for (int i = 0; i < st->sym_count; i++) {
        if (st->syms[i].bind != ONE_STB_LOCAL || !st->syms[i].defined) {
            if (strncmp(st->syms[i].name, ".L", 2) == 0 && !st->syms[i].defined) continue;
            sym_order[total_syms] = i; sym_is_sec[total_syms] = 0;
            total_syms++;
        }
    }

    /* Assign section ELF indices: 0=NULL, 1=.strtab, 2..=user secs, then .rela.*, then .symtab */
    int strtab_idx = 1;
    int next_sh = 2;
    for (int i = 0; i < st->sec_count; i++) {
        ((mc_state_t *)st)->secs[i].elf_idx = next_sh++;
    }
    int rela_sh_idx[MAX_SECS];
    int rela_counts[MAX_SECS];
    memset(rela_counts, 0, sizeof(rela_counts));
    for (int i = 0; i < st->fixup_count; i++) {
        if (st->fixups[i].r_type != 0) rela_counts[st->fixups[i].sec_idx]++;
    }
    for (int i = 0; i < st->sec_count; i++) {
        rela_sh_idx[i] = (rela_counts[i] > 0) ? next_sh++ : -1;
    }
    int symtab_idx = next_sh++;
    int shnum = next_sh;

    /* Helper to intern strings. */
    uint32_t sec_name_off[MAX_SECS];
    uint32_t rela_name_off[MAX_SECS];
    uint32_t sh_strtab_name = (uint32_t)shstr_len;
    strcpy(shstrtab + shstr_len, ".strtab"); shstr_len += 8;
    for (int i = 0; i < st->sec_count; i++) {
        sec_name_off[i] = (uint32_t)shstr_len;
        size_t l = strlen(st->secs[i].name) + 1;
        memcpy(shstrtab + shstr_len, st->secs[i].name, l); shstr_len += l;
    }
    for (int i = 0; i < st->sec_count; i++) {
        if (rela_sh_idx[i] >= 0) {
            rela_name_off[i] = (uint32_t)shstr_len;
            shstr_len += (size_t)snprintf(shstrtab + shstr_len, sizeof(shstrtab) - shstr_len, ".rela%s", st->secs[i].name) + 1;
        }
    }
    uint32_t sh_symtab_name = (uint32_t)shstr_len;
    strcpy(shstrtab + shstr_len, ".symtab"); shstr_len += 8;

    /* Build ELF symbol entries. */
    uint8_t sym_buf[MAX_SYMS * 24];
    memset(sym_buf, 0, (size_t)total_syms * 24);
    for (int i = 1; i < total_syms; i++) {
        uint8_t *p = sym_buf + i * 24;
        if (sym_is_sec[i]) {
            int si = sym_order[i];
            p[4] = ONE_STT_SECTION; /* local, section */
            uint16_t shndx = (uint16_t)st->secs[si].elf_idx;
            memcpy(p + 6, &shndx, 2);
        } else {
            const mc_sym_t *s = &st->syms[sym_order[i]];
            uint32_t noff = (uint32_t)str_len;
            size_t nl = strlen(s->name) + 1;
            memcpy(strtab + str_len, s->name, nl); str_len += nl;
            memcpy(p + 0, &noff, 4);
            uint8_t info = (uint8_t)((s->bind << 4) | (s->type & 0xFu));
            p[4] = info;
            uint16_t shndx = s->defined ? (uint16_t)st->secs[s->sec_idx].elf_idx : ONE_SHN_UNDEF;
            memcpy(p + 6, &shndx, 2);
            memcpy(p + 8, &s->value, 8);
            memcpy(p + 16, &s->size, 8);
        }
    }

    /* Open output file (or stdout). */
    FILE *fp = (out_path && strcmp(out_path, "-") != 0) ? fopen(out_path, "wb") : stdout;
    if (!fp) return -1;

    /* Lay out file offsets. */
    uint64_t off = 64;
    uint64_t sec_off[MAX_SECS];
    for (int i = 0; i < st->sec_count; i++) {
        sec_off[i] = off;
        if (st->secs[i].sh_type != ONE_SHT_NOBITS) off += st->secs[i].size;
    }
    while (off & 7) off++;
    uint64_t symtab_off = off;
    off += (uint64_t)total_syms * 24;
    uint64_t rela_off[MAX_SECS];
    for (int i = 0; i < st->sec_count; i++) {
        rela_off[i] = off;
        if (rela_counts[i] > 0) off += (uint64_t)rela_counts[i] * 24;
    }
    uint64_t strtab_off = off;
    off += str_len + shstr_len;
    while (off & 7) off++;
    uint64_t shoff = off;

    /* ELF64 header. */
    uint8_t ehdr[64];
    memset(ehdr, 0, sizeof(ehdr));
    ehdr[0] = 0x7f; ehdr[1] = 'E'; ehdr[2] = 'L'; ehdr[3] = 'F';
    ehdr[4] = ONE_ELFCLASS64; ehdr[5] = ONE_ELFDATA2LSB; ehdr[6] = 1;
    uint16_t e_type = ONE_ET_REL, e_mach = ONE_EM_AARCH64;
    uint32_t e_ver = 1;
    uint16_t e_ehsz = 64, e_shent = 64, e_shn = (uint16_t)shnum, e_shstr = (uint16_t)strtab_idx;
    memcpy(ehdr + 16, &e_type, 2);
    memcpy(ehdr + 18, &e_mach, 2);
    memcpy(ehdr + 20, &e_ver, 4);
    memcpy(ehdr + 40, &shoff, 8);
    memcpy(ehdr + 52, &e_ehsz, 2);
    memcpy(ehdr + 58, &e_shent, 2);
    memcpy(ehdr + 60, &e_shn, 2);
    memcpy(ehdr + 62, &e_shstr, 2);
    fwrite(ehdr, 1, 64, fp);

    /* Write section data. */
    for (int i = 0; i < st->sec_count; i++) {
        if (st->secs[i].sh_type != ONE_SHT_NOBITS && st->secs[i].size > 0) {
            fwrite(st->secs[i].data, 1, st->secs[i].size, fp);
        }
    }
    uint64_t cur = 64;
    for (int i = 0; i < st->sec_count; i++) {
        if (st->secs[i].sh_type != ONE_SHT_NOBITS) cur += st->secs[i].size;
    }
    while (cur < symtab_off) { fputc(0, fp); cur++; }
    fwrite(sym_buf, 1, (size_t)total_syms * 24, fp);
    cur += (uint64_t)total_syms * 24;

    /* Write relocations. */
    for (int i = 0; i < st->sec_count; i++) {
        if (rela_counts[i] == 0) continue;
        for (int j = 0; j < st->fixup_count; j++) {
            const mc_sec_fixup_t *fx = &st->fixups[j];
            if (fx->sec_idx != i || fx->r_type == 0) continue;
            int si = find_sym(st, fx->expr.sym);
            uint32_t elf_sym = 0;
            int64_t addend = fx->expr.val;
            if (si >= 0 && st->syms[si].bind == ONE_STB_LOCAL && st->syms[si].defined) {
                /* Convert local symbol relocation to section symbol + offset. */
                elf_sym = (uint32_t)st->secs[st->syms[si].sec_idx].sym_idx;
                addend += (int64_t)st->syms[si].value;
            } else {
                elf_sym = (uint32_t)find_elf_sym_idx(st, sym_order, sym_is_sec, total_syms, fx->expr.sym);
            }
            uint64_t info = ((uint64_t)elf_sym << 32) | (uint64_t)fx->r_type;
            fwrite(&fx->offset, 8, 1, fp);
            fwrite(&info, 8, 1, fp);
            fwrite(&addend, 8, 1, fp);
            cur += 24;
        }
    }

    /* Write combined strtab (sym strtab + shstrtab). */
    fwrite(strtab, 1, str_len, fp);
    fwrite(shstrtab, 1, shstr_len, fp);
    cur += str_len + shstr_len;
    while (cur < shoff) { fputc(0, fp); cur++; }

    /* Write section headers. */
    uint8_t sh[64];
    memset(sh, 0, sizeof(sh));
    fwrite(sh, 1, 64, fp); /* 0: NULL */

    /* 1: .strtab */
    memset(sh, 0, sizeof(sh));
    uint32_t st_type = ONE_SHT_STRTAB;
    uint64_t st_sz = str_len + shstr_len, st_al = 1;
    memcpy(sh + 0, &sh_strtab_name, 4);
    memcpy(sh + 4, &st_type, 4);
    memcpy(sh + 24, &strtab_off, 8);
    memcpy(sh + 32, &st_sz, 8);
    memcpy(sh + 48, &st_al, 8);
    fwrite(sh, 1, 64, fp);

    /* Adjust shstrtab offsets for combined table. */
    uint64_t shstr_base = str_len;
    (void)shstr_base;
    /* Recompute by rewriting .strtab? Even simpler: point e_shstrndx to .strtab and add str_len to sh_name! */
    fseek(fp, -64, SEEK_CUR);
    uint32_t adj_shstr = (uint32_t)(shstr_base + sh_strtab_name);
    memcpy(sh + 0, &adj_shstr, 4);
    fwrite(sh, 1, 64, fp);

    /* User sections. */
    for (int i = 0; i < st->sec_count; i++) {
        const mc_sec_t *s = &st->secs[i];
        memset(sh, 0, sizeof(sh));
        uint32_t n_off = (uint32_t)(shstr_base + sec_name_off[i]);
        uint64_t ssz = (s->sh_type == ONE_SHT_NOBITS) ? s->nobits_size : s->size;
        memcpy(sh + 0, &n_off, 4);
        memcpy(sh + 4, &s->sh_type, 4);
        memcpy(sh + 8, &s->sh_flags, 8);
        memcpy(sh + 24, &sec_off[i], 8);
        memcpy(sh + 32, &ssz, 8);
        memcpy(sh + 48, &s->sh_align, 8);
        fwrite(sh, 1, 64, fp);
    }

    /* .rela.* sections. */
    for (int i = 0; i < st->sec_count; i++) {
        if (rela_counts[i] == 0) continue;
        memset(sh, 0, sizeof(sh));
        uint32_t n_off = (uint32_t)(shstr_base + rela_name_off[i]);
        uint32_t rtype = ONE_SHT_RELA;
        uint64_t rflags = ONE_SHF_INFO_LINK;
        uint64_t rsz = (uint64_t)rela_counts[i] * 24, ral = 8, rent = 24;
        uint32_t rlink = (uint32_t)symtab_idx, rinfo = (uint32_t)st->secs[i].elf_idx;
        memcpy(sh + 0, &n_off, 4);
        memcpy(sh + 4, &rtype, 4);
        memcpy(sh + 8, &rflags, 8);
        memcpy(sh + 24, &rela_off[i], 8);
        memcpy(sh + 32, &rsz, 8);
        memcpy(sh + 40, &rlink, 4);
        memcpy(sh + 44, &rinfo, 4);
        memcpy(sh + 48, &ral, 8);
        memcpy(sh + 56, &rent, 8);
        fwrite(sh, 1, 64, fp);
    }

    /* .symtab */
    memset(sh, 0, sizeof(sh));
    uint32_t n_off = (uint32_t)(shstr_base + sh_symtab_name);
    uint32_t sy_type = ONE_SHT_SYMTAB;
    uint64_t sy_sz = (uint64_t)total_syms * 24, sy_al = 8, sy_ent = 24;
    uint32_t sy_link = (uint32_t)strtab_idx, sy_info = (uint32_t)local_count;
    memcpy(sh + 0, &n_off, 4);
    memcpy(sh + 4, &sy_type, 4);
    memcpy(sh + 24, &symtab_off, 8);
    memcpy(sh + 32, &sy_sz, 8);
    memcpy(sh + 40, &sy_link, 4);
    memcpy(sh + 44, &sy_info, 4);
    memcpy(sh + 48, &sy_al, 8);
    memcpy(sh + 56, &sy_ent, 8);
    fwrite(sh, 1, 64, fp);

    if (fp != stdout) fclose(fp);
    return 0;
}

int mc_assemble_file(const mc_opts_t *opts) {
    FILE *in = (opts->input_path && strcmp(opts->input_path, "-") != 0)
                   ? fopen(opts->input_path, "r") : stdin;
    if (!in) {
        fprintf(stderr, "one-mc: error: cannot open '%s'\n", opts->input_path);
        return 1;
    }

    mc_state_t *st = (mc_state_t *)calloc(1, sizeof(*st));
    st->cur_sec = find_or_add_sec(st, ".text", ONE_SHT_PROGBITS, ONE_SHF_ALLOC | ONE_SHF_EXECINSTR, 4);

    FILE *out = stdout;
    int close_out = 0;
    if (!opts->filetype_obj && opts->output_path && strcmp(opts->output_path, "-") != 0) {
        out = fopen(opts->output_path, "w");
        if (!out) { fclose(in); free(st); return 1; }
        close_out = 1;
    }

    char raw[1024];
    int line_no = 0;
    while (fgets(raw, sizeof(raw), in)) {
        line_no++;
        strip_comment(raw);
        char *p = trim(raw);
        if (!*p) continue;

        /* Handle labels before instruction/directive. */
        while (p && *p) {
            char *colon = strchr(p, ':');
            if (!colon) break;
            /* Ignore :lo12: etc. inside operands. */
            char *ws = p;
            while (*ws && !isspace((unsigned char)*ws) && ws < colon) ws++;
            if (ws < colon) break;
            *colon = '\0';
            char *lbl = trim(p);
            if (*lbl) {
                if (isdigit((unsigned char)lbl[0])) {
                    if (st->numlbl_count < MAX_NUMLBL) {
                        mc_numlbl_t *nl = &st->numlbls[st->numlbl_count++];
                        nl->num = (int)strtol(lbl, NULL, 10);
                        nl->sec_idx = st->cur_sec;
                        nl->offset = sec_pos(&st->secs[st->cur_sec]);
                    }
                } else {
                    int si = find_or_add_sym(st, lbl);
                    if (si >= 0) {
                        st->syms[si].sec_idx = st->cur_sec;
                        st->syms[si].value = sec_pos(&st->secs[st->cur_sec]);
                        st->syms[si].defined = 1;
                    }
                }
            }
            p = trim(colon + 1);
        }
        if (!*p) continue;

        /* Split first token (directive or mnemonic) and rest. */
        char *sp = p;
        while (*sp && !isspace((unsigned char)*sp)) sp++;
        char *rest = "";
        if (*sp) { *sp = '\0'; rest = trim(sp + 1); }

        if (p[0] == '.') {
            if (strcmp(p, ".text") == 0) {
                st->cur_sec = find_or_add_sec(st, ".text", ONE_SHT_PROGBITS, ONE_SHF_ALLOC | ONE_SHF_EXECINSTR, 4);
            } else if (strcmp(p, ".data") == 0) {
                st->cur_sec = find_or_add_sec(st, ".data", ONE_SHT_PROGBITS, ONE_SHF_ALLOC | ONE_SHF_WRITE, 1);
            } else if (strcmp(p, ".bss") == 0) {
                st->cur_sec = find_or_add_sec(st, ".bss", ONE_SHT_NOBITS, ONE_SHF_ALLOC | ONE_SHF_WRITE, 1);
            } else if (strcmp(p, ".section") == 0) {
                char *parts[4];
                int np = split_csv(rest, parts, 4);
                if (np < 1) { asm_err(st, opts->input_path, line_no, "missing section name"); continue; }
                uint64_t flags = 0;
                uint32_t type = ONE_SHT_PROGBITS;
                if (np >= 2) {
                    if (strchr(parts[1], 'a')) flags |= ONE_SHF_ALLOC;
                    if (strchr(parts[1], 'w')) flags |= ONE_SHF_WRITE;
                    if (strchr(parts[1], 'x')) flags |= ONE_SHF_EXECINSTR;
                    if (strchr(parts[1], 'M')) flags |= ONE_SHF_MERGE;
                    if (strchr(parts[1], 'S')) flags |= ONE_SHF_STRINGS;
                }
                if (np >= 3 && strstr(parts[2], "nobits")) type = ONE_SHT_NOBITS;
                st->cur_sec = find_or_add_sec(st, parts[0], type, flags, (flags & ONE_SHF_EXECINSTR) ? 4 : 1);
            } else if (strcmp(p, ".globl") == 0 || strcmp(p, ".global") == 0) {
                int si = find_or_add_sym(st, rest);
                if (si >= 0) st->syms[si].bind = ONE_STB_GLOBAL;
            } else if (strcmp(p, ".local") == 0) {
                int si = find_or_add_sym(st, rest);
                if (si >= 0) st->syms[si].bind = ONE_STB_LOCAL;
            } else if (strcmp(p, ".weak") == 0) {
                int si = find_or_add_sym(st, rest);
                if (si >= 0) st->syms[si].bind = ONE_STB_WEAK;
            } else if (strcmp(p, ".type") == 0) {
                char *parts[2];
                if (split_csv(rest, parts, 2) == 2) {
                    int si = find_or_add_sym(st, parts[0]);
                    if (si >= 0) {
                        if (strstr(parts[1], "function")) st->syms[si].type = ONE_STT_FUNC;
                        else if (strstr(parts[1], "object")) st->syms[si].type = ONE_STT_OBJECT;
                    }
                }
            } else if (strcmp(p, ".size") == 0) {
                char *parts[2];
                if (split_csv(rest, parts, 2) == 2) {
                    int si = find_or_add_sym(st, parts[0]);
                    int64_t val = 0; mc_expr_t dummy;
                    if (si >= 0 && eval_data_expr(st, parts[1], st->cur_sec, &val, &dummy) == 0) {
                        st->syms[si].size = (uint64_t)val;
                    }
                }
            } else if (strcmp(p, ".p2align") == 0 || strcmp(p, ".align") == 0) {
                char *parts[2];
                int np = split_csv(rest, parts, 2);
                int64_t pow2 = 0, fill = 0;
                mc_expr_t dummy;
                if (np >= 1 && eval_data_expr(st, parts[0], st->cur_sec, &pow2, &dummy) == 0 && pow2 >= 0 && pow2 < 20) {
                    if (np >= 2) eval_data_expr(st, parts[1], st->cur_sec, &fill, &dummy);
                    sec_align(&st->secs[st->cur_sec], 1u << pow2, (uint8_t)fill);
                } else {
                    asm_err(st, opts->input_path, line_no, "invalid alignment");
                }
            } else if (strcmp(p, ".balign") == 0) {
                char *parts[2];
                int np = split_csv(rest, parts, 2);
                int64_t al = 0, fill = 0;
                mc_expr_t dummy;
                if (np >= 1 && eval_data_expr(st, parts[0], st->cur_sec, &al, &dummy) == 0 && al > 0 && (al & (al - 1)) == 0) {
                    if (np >= 2) eval_data_expr(st, parts[1], st->cur_sec, &fill, &dummy);
                    sec_align(&st->secs[st->cur_sec], (size_t)al, (uint8_t)fill);
                } else {
                    asm_err(st, opts->input_path, line_no, "invalid .balign");
                }
            } else if (strcmp(p, ".byte") == 0 || strcmp(p, ".hword") == 0 || strcmp(p, ".short") == 0 ||
                       strcmp(p, ".2byte") == 0 || strcmp(p, ".word") == 0 || strcmp(p, ".long") == 0 ||
                       strcmp(p, ".4byte") == 0 || strcmp(p, ".xword") == 0 || strcmp(p, ".quad") == 0 ||
                       strcmp(p, ".8byte") == 0 || strcmp(p, ".inst") == 0) {
                int sz = (strcmp(p, ".byte") == 0) ? 1
                       : (strcmp(p, ".hword") == 0 || strcmp(p, ".short") == 0 || strcmp(p, ".2byte") == 0) ? 2
                       : (strcmp(p, ".word") == 0 || strcmp(p, ".long") == 0 || strcmp(p, ".4byte") == 0 || strcmp(p, ".inst") == 0) ? 4
                       : 8;
                char *parts[64];
                int np = split_csv(rest, parts, 64);
                for (int i = 0; i < np; i++) {
                    int64_t val = 0; mc_expr_t se;
                    int r = eval_data_expr(st, parts[i], st->cur_sec, &val, &se);
                    if (r == 1 && st->fixup_count < MAX_FIXUPS) {
                        if (!se.is_local_num && se.sym[0] != '\0') {
                            (void)find_or_add_sym(st, se.sym);
                        }
                        mc_sec_fixup_t *fx = &st->fixups[st->fixup_count++];
                        fx->sec_idx = st->cur_sec;
                        fx->offset = sec_pos(&st->secs[st->cur_sec]);
                        fx->r_type = (sz == 8) ? 257u : (sz == 4) ? 258u : (sz == 2) ? 259u : 0u;
                        fx->expr = se;
                        fx->is_data = 1;
                        fx->data_size = sz;
                    } else if (r < 0) {
                        asm_err(st, opts->input_path, line_no, "invalid data expression");
                    }
                    if (sz == 1 && r == 0 && (val < -128 || val > 255)) {
                        asm_err(st, opts->input_path, line_no, "byte value out of range");
                    }
                    sec_emit_le(&st->secs[st->cur_sec], (uint64_t)val, sz);
                }
            } else if (strcmp(p, ".ascii") == 0 || strcmp(p, ".asciz") == 0 || strcmp(p, ".string") == 0) {
                int add_nul = (strcmp(p, ".ascii") != 0);
                char *parts[32];
                int np = split_csv(rest, parts, 32);
                for (int i = 0; i < np; i++) {
                    uint8_t sbuf[1024]; size_t slen = 0;
                    if (parse_str_lit(parts[i], sbuf, sizeof(sbuf), &slen) != 0) {
                        asm_err(st, opts->input_path, line_no, "invalid string literal");
                        continue;
                    }
                    for (size_t k = 0; k < slen; k++) sec_emit_byte(&st->secs[st->cur_sec], sbuf[k]);
                    if (add_nul) sec_emit_byte(&st->secs[st->cur_sec], 0);
                }
            } else if (strcmp(p, ".zero") == 0 || strcmp(p, ".skip") == 0) {
                char *parts[2];
                int np = split_csv(rest, parts, 2);
                int64_t cnt = 0, fill = 0; mc_expr_t dummy;
                if (np >= 1 && eval_data_expr(st, parts[0], st->cur_sec, &cnt, &dummy) == 0 && cnt >= 0) {
                    if (np >= 2) eval_data_expr(st, parts[1], st->cur_sec, &fill, &dummy);
                    for (int64_t k = 0; k < cnt; k++) sec_emit_byte(&st->secs[st->cur_sec], (uint8_t)fill);
                } else {
                    asm_err(st, opts->input_path, line_no, "invalid .zero/.skip count");
                }
            } else if (strcmp(p, ".set") == 0 || strcmp(p, ".equ") == 0) {
                char *parts[2];
                if (split_csv(rest, parts, 2) == 2) {
                    int64_t val = 0; mc_expr_t dummy;
                    if (eval_data_expr(st, parts[1], st->cur_sec, &val, &dummy) == 0 && st->equ_count < MAX_EQU) {
                        strncpy(st->equs[st->equ_count].name, parts[0], sizeof(st->equs[0].name) - 1);
                        st->equs[st->equ_count].val = val;
                        st->equs[st->equ_count].sec_idx = -1;
                        st->equ_count++;
                    }
                }
            } else if (strcmp(p, ".file") == 0 || strcmp(p, ".ident") == 0 ||
                       strcmp(p, ".addrsig") == 0 || strcmp(p, ".addrsig_sym") == 0) {
                /* Accepted and ignored. */
            } else {
                asm_err(st, opts->input_path, line_no, "unknown directive");
            }
            continue;
        }

        /* Instruction line. */
        uint32_t insn = 0;
        mc_fixup_t fx;
        if (mc_encode_insn(opts->input_path, line_no, p, rest, &insn, &fx) != 0) {
            st->errors++;
            continue;
        }
        uint64_t off = sec_pos(&st->secs[st->cur_sec]);
        sec_emit_le(&st->secs[st->cur_sec], insn, 4);
        if (fx.needed && st->fixup_count < MAX_FIXUPS) {
            if (!fx.expr.is_local_num && fx.expr.sym[0] != '\0') {
                (void)find_or_add_sym(st, fx.expr.sym);
            }
            mc_sec_fixup_t *sf = &st->fixups[st->fixup_count++];
            sf->sec_idx = st->cur_sec;
            sf->offset = off;
            sf->r_type = fx.r_type;
            sf->expr = fx.expr;
            sf->is_data = 0;
        }
        if (opts->show_encoding) {
            fprintf(out, "\t%s%s%s // encoding: [0x%02x,0x%02x,0x%02x,0x%02x]\n",
                    p, *rest ? " " : "", rest,
                    (unsigned)(insn & 0xFFu), (unsigned)((insn >> 8) & 0xFFu),
                    (unsigned)((insn >> 16) & 0xFFu), (unsigned)((insn >> 24) & 0xFFu));
        }
    }
    if (in != stdin) fclose(in);

    /* Resolve intra-section PC-relative fixups (including numeric local labels). */
    for (int i = 0; i < st->fixup_count; i++) {
        mc_sec_fixup_t *fx = &st->fixups[i];
        if (fx->is_data || fx->r_type == 0) continue;
        uint64_t target = 0;
        int resolved = 0;
        if (fx->expr.is_local_num) {
            if (resolve_numlbl(st, fx->sec_idx, fx->offset, fx->expr.local_num, fx->expr.local_fwd, &target) == 0) {
                resolved = 1;
            }
        } else if (fx->expr.mod == MC_MOD_NONE) {
            int si = find_sym(st, fx->expr.sym);
            if (si >= 0 && st->syms[si].defined && st->syms[si].sec_idx == fx->sec_idx &&
                st->syms[si].bind == ONE_STB_LOCAL) {
                target = (uint64_t)((int64_t)st->syms[si].value + fx->expr.val);
                resolved = 1;
            }
        }
        if (resolved) {
            int64_t delta = (int64_t)target - (int64_t)fx->offset;
            uint8_t *p = st->secs[fx->sec_idx].data + fx->offset;
            uint32_t insn = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
            if (fx->r_type == 282u || fx->r_type == 283u) {
                insn = (insn & 0xFC000000u) | (((uint32_t)(delta >> 2)) & 0x03FFFFFFu);
            } else if (fx->r_type == 280u || fx->r_type == 273u) {
                insn = (insn & 0xFF00001Fu) | ((((uint32_t)(delta >> 2)) & 0x7FFFFu) << 5);
            } else if (fx->r_type == 279u) {
                insn = (insn & 0xFFF8001Fu) | ((((uint32_t)(delta >> 2)) & 0x3FFFu) << 5);
            } else if (fx->r_type == 274u) {
                uint32_t immlo = (uint32_t)delta & 3u;
                uint32_t immhi = ((uint32_t)delta >> 2) & 0x7FFFFu;
                insn = (insn & 0x9F00001Fu) | (immlo << 29) | (immhi << 5);
            }
            p[0] = (uint8_t)insn; p[1] = (uint8_t)(insn >> 8); p[2] = (uint8_t)(insn >> 16); p[3] = (uint8_t)(insn >> 24);
            fx->r_type = 0; /* no relocation needed */
        }
    }

    int rc = (st->errors > 0) ? 1 : 0;
    if (rc == 0 && opts->filetype_obj) {
        if (write_elf64(st, opts->output_path) != 0) rc = 1;
    }

    if (close_out) fclose(out);
    for (int i = 0; i < st->sec_count; i++) free(st->secs[i].data);
    free(st);
    return rc;
}
