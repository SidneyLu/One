#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "one_mc.h"

/* AArch64 ELF relocation codes. */
#define R_AARCH64_NONE                 0u
#define R_AARCH64_ABS64                257u
#define R_AARCH64_ABS32                258u
#define R_AARCH64_ABS16                259u
#define R_AARCH64_MOVW_UABS_G0         263u
#define R_AARCH64_MOVW_UABS_G0_NC      264u
#define R_AARCH64_MOVW_UABS_G1         265u
#define R_AARCH64_MOVW_UABS_G1_NC      266u
#define R_AARCH64_MOVW_UABS_G2         267u
#define R_AARCH64_MOVW_UABS_G2_NC      268u
#define R_AARCH64_MOVW_UABS_G3         269u
#define R_AARCH64_LD_PREL_LO19         273u
#define R_AARCH64_ADR_PREL_LO21        274u
#define R_AARCH64_ADR_PREL_PG_HI21     275u
#define R_AARCH64_ADD_ABS_LO12_NC      277u
#define R_AARCH64_LDST8_ABS_LO12_NC    278u
#define R_AARCH64_TSTBR14              279u
#define R_AARCH64_CONDBR19             280u
#define R_AARCH64_JUMP26               282u
#define R_AARCH64_CALL26               283u
#define R_AARCH64_LDST16_ABS_LO12_NC   284u
#define R_AARCH64_LDST32_ABS_LO12_NC   285u
#define R_AARCH64_LDST64_ABS_LO12_NC   286u
#define R_AARCH64_LDST128_ABS_LO12_NC  299u

static int mc_err(const char *file, int line, const char *msg) {
    fprintf(stderr, "%s:%d:1: error: %s\n", file ? file : "<stdin>", line, msg);
    return -1;
}

static char *trim_ws(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}

static void str_lower(char *s) {
    for (; *s; s++) *s = (char)tolower((unsigned char)*s);
}

/* Split operand string by top-level commas (ignoring brackets []). */
static int split_ops(char *buf, char *ops[], int max_ops) {
    int count = 0;
    char *p = trim_ws(buf);
    if (!*p) return 0;
    int depth = 0;
    char *start = p;
    for (; *p; p++) {
        if (*p == '[') depth++;
        else if (*p == ']' && depth > 0) depth--;
        else if (*p == ',' && depth == 0) {
            *p = '\0';
            if (count < max_ops) ops[count++] = trim_ws(start);
            start = p + 1;
        }
    }
    if (count < max_ops) ops[count++] = trim_ws(start);
    return count;
}

/* Parse a general-purpose register name. Returns 0..31 on success, -1 on error. */
static int parse_gpr(const char *s, int *sf_out, int *is_sp_out) {
    char tmp[16];
    size_t n = strlen(s);
    if (n == 0 || n >= sizeof(tmp)) return -1;
    memcpy(tmp, s, n + 1);
    str_lower(tmp);

    if (strcmp(tmp, "sp") == 0) { if (sf_out) *sf_out = 1; if (is_sp_out) *is_sp_out = 1; return 31; }
    if (strcmp(tmp, "wsp") == 0) { if (sf_out) *sf_out = 0; if (is_sp_out) *is_sp_out = 1; return 31; }
    if (strcmp(tmp, "xzr") == 0) { if (sf_out) *sf_out = 1; if (is_sp_out) *is_sp_out = 0; return 31; }
    if (strcmp(tmp, "wzr") == 0) { if (sf_out) *sf_out = 0; if (is_sp_out) *is_sp_out = 0; return 31; }
    if (strcmp(tmp, "fp") == 0) { if (sf_out) *sf_out = 1; if (is_sp_out) *is_sp_out = 0; return 29; }
    if (strcmp(tmp, "lr") == 0) { if (sf_out) *sf_out = 1; if (is_sp_out) *is_sp_out = 0; return 30; }

    int sf = -1;
    if (tmp[0] == 'x') sf = 1;
    else if (tmp[0] == 'w') sf = 0;
    else return -1;
    if (!isdigit((unsigned char)tmp[1])) return -1;
    char *end = NULL;
    long r = strtol(tmp + 1, &end, 10);
    if (*end != '\0' || r < 0 || r > 30) return -1;
    if (sf_out) *sf_out = sf;
    if (is_sp_out) *is_sp_out = 0;
    return (int)r;
}

static int parse_qreg(const char *s) {
    if ((s[0] != 'q' && s[0] != 'Q') || !isdigit((unsigned char)s[1])) return -1;
    char *end = NULL;
    long r = strtol(s + 1, &end, 10);
    if (*end != '\0' || r < 0 || r > 31) return -1;
    return (int)r;
}

static int parse_cond(const char *s) {
    char tmp[8];
    if (strlen(s) >= sizeof(tmp)) return -1;
    strcpy(tmp, s);
    str_lower(tmp);
    if (strcmp(tmp, "eq") == 0) return 0;
    if (strcmp(tmp, "ne") == 0) return 1;
    if (strcmp(tmp, "cs") == 0 || strcmp(tmp, "hs") == 0) return 2;
    if (strcmp(tmp, "cc") == 0 || strcmp(tmp, "lo") == 0) return 3;
    if (strcmp(tmp, "mi") == 0) return 4;
    if (strcmp(tmp, "pl") == 0) return 5;
    if (strcmp(tmp, "vs") == 0) return 6;
    if (strcmp(tmp, "vc") == 0) return 7;
    if (strcmp(tmp, "hi") == 0) return 8;
    if (strcmp(tmp, "ls") == 0) return 9;
    if (strcmp(tmp, "ge") == 0) return 10;
    if (strcmp(tmp, "lt") == 0) return 11;
    if (strcmp(tmp, "gt") == 0) return 12;
    if (strcmp(tmp, "le") == 0) return 13;
    if (strcmp(tmp, "al") == 0) return 14;
    if (strcmp(tmp, "nv") == 0) return 15;
    return -1;
}

/* ---------------- Simple Expression Parser ---------------- */

typedef struct { const char *p; } expr_p_t;

static void ep_ws(expr_p_t *ep) { while (*ep->p && isspace((unsigned char)*ep->p)) ep->p++; }

static int parse_int_lit(expr_p_t *ep, int64_t *out) {
    ep_ws(ep);
    if (*ep->p == '\'') {
        ep->p++;
        int ch = 0;
        if (*ep->p == '\\' && ep->p[1]) {
            ep->p++;
            switch (*ep->p) {
            case 'n': ch = '\n'; break;
            case 't': ch = '\t'; break;
            case 'r': ch = '\r'; break;
            case '0': ch = '\0'; break;
            case '\\': ch = '\\'; break;
            case '\'': ch = '\''; break;
            default: ch = (unsigned char)*ep->p; break;
            }
            ep->p++;
        } else {
            ch = (unsigned char)*ep->p++;
        }
        if (*ep->p == '\'') ep->p++;
        *out = ch;
        return 0;
    }
    if (!isdigit((unsigned char)*ep->p)) return -1;
    if (ep->p[0] == '0' && (ep->p[1] == 'b' || ep->p[1] == 'B')) {
        ep->p += 2;
        uint64_t v = 0;
        while (*ep->p == '0' || *ep->p == '1') v = (v << 1) | (uint64_t)(*ep->p++ - '0');
        *out = (int64_t)v;
        return 0;
    }
    char *end = NULL;
    unsigned long long v = strtoull(ep->p, &end, 0);
    if (end == ep->p) return -1;
    ep->p = end;
    *out = (int64_t)v;
    return 0;
}

static int ep_bitor(expr_p_t *ep, int64_t *out);
static int ep_primary(expr_p_t *ep, int64_t *out) {
    ep_ws(ep);
    if (*ep->p == '(') {
        ep->p++;
        if (ep_bitor(ep, out) != 0) return -1;
        ep_ws(ep);
        if (*ep->p != ')') return -1;
        ep->p++;
        return 0;
    }
    if (*ep->p == '-') { ep->p++; if (ep_primary(ep, out) != 0) return -1; *out = -*out; return 0; }
    if (*ep->p == '+') { ep->p++; return ep_primary(ep, out); }
    if (*ep->p == '~') { ep->p++; if (ep_primary(ep, out) != 0) return -1; *out = ~*out; return 0; }
    return parse_int_lit(ep, out);
}

static int ep_mul(expr_p_t *ep, int64_t *out) {
    if (ep_primary(ep, out) != 0) return -1;
    for (;;) {
        ep_ws(ep);
        char op = *ep->p;
        if (op != '*' && op != '/' && op != '%') break;
        ep->p++;
        int64_t r = 0;
        if (ep_primary(ep, &r) != 0) return -1;
        if (op == '*') *out *= r;
        else if (op == '/') { if (r == 0) return -1; *out /= r; }
        else { if (r == 0) return -1; *out %= r; }
    }
    return 0;
}

static int ep_add(expr_p_t *ep, int64_t *out) {
    if (ep_mul(ep, out) != 0) return -1;
    for (;;) {
        ep_ws(ep);
        char op = *ep->p;
        if (op != '+' && op != '-') break;
        ep->p++;
        int64_t r = 0;
        if (ep_mul(ep, &r) != 0) return -1;
        *out = (op == '+') ? (*out + r) : (*out - r);
    }
    return 0;
}

static int ep_shift(expr_p_t *ep, int64_t *out) {
    if (ep_add(ep, out) != 0) return -1;
    for (;;) {
        ep_ws(ep);
        if (ep->p[0] == '<' && ep->p[1] == '<') {
            ep->p += 2;
            int64_t r = 0;
            if (ep_add(ep, &r) != 0) return -1;
            *out = (int64_t)((uint64_t)*out << r);
        } else if (ep->p[0] == '>' && ep->p[1] == '>') {
            ep->p += 2;
            int64_t r = 0;
            if (ep_add(ep, &r) != 0) return -1;
            *out = (int64_t)((uint64_t)*out >> r);
        } else break;
    }
    return 0;
}

static int ep_bitand(expr_p_t *ep, int64_t *out) {
    if (ep_shift(ep, out) != 0) return -1;
    for (;;) {
        ep_ws(ep);
        if (*ep->p != '&') break;
        ep->p++;
        int64_t r = 0;
        if (ep_shift(ep, &r) != 0) return -1;
        *out &= r;
    }
    return 0;
}

static int ep_bitxor(expr_p_t *ep, int64_t *out) {
    if (ep_bitand(ep, out) != 0) return -1;
    for (;;) {
        ep_ws(ep);
        if (*ep->p != '^') break;
        ep->p++;
        int64_t r = 0;
        if (ep_bitand(ep, &r) != 0) return -1;
        *out ^= r;
    }
    return 0;
}

static int ep_bitor(expr_p_t *ep, int64_t *out) {
    if (ep_bitxor(ep, out) != 0) return -1;
    for (;;) {
        ep_ws(ep);
        if (*ep->p != '|') break;
        ep->p++;
        int64_t r = 0;
        if (ep_bitxor(ep, &r) != 0) return -1;
        *out |= r;
    }
    return 0;
}

int mc_parse_expr(const char *s, mc_expr_t *out) {
    memset(out, 0, sizeof(*out));
    while (*s && isspace((unsigned char)*s)) s++;
    if (*s == '#') s++;
    while (*s && isspace((unsigned char)*s)) s++;

    /* Relocation modifier :mod: */
    if (*s == ':') {
        const char *end = strchr(s + 1, ':');
        if (!end) return -1;
        char mod[32];
        size_t ml = (size_t)(end - (s + 1));
        if (ml >= sizeof(mod)) return -1;
        memcpy(mod, s + 1, ml);
        mod[ml] = '\0';
        str_lower(mod);
        if (strcmp(mod, "lo12") == 0) out->mod = MC_MOD_LO12;
        else if (strcmp(mod, "abs_g0") == 0) out->mod = MC_MOD_ABS_G0;
        else if (strcmp(mod, "abs_g0_nc") == 0) out->mod = MC_MOD_ABS_G0_NC;
        else if (strcmp(mod, "abs_g1") == 0) out->mod = MC_MOD_ABS_G1;
        else if (strcmp(mod, "abs_g1_nc") == 0) out->mod = MC_MOD_ABS_G1_NC;
        else if (strcmp(mod, "abs_g2") == 0) out->mod = MC_MOD_ABS_G2;
        else if (strcmp(mod, "abs_g2_nc") == 0) out->mod = MC_MOD_ABS_G2_NC;
        else if (strcmp(mod, "abs_g3") == 0) out->mod = MC_MOD_ABS_G3;
        else return -1;
        s = end + 1;
        while (*s && isspace((unsigned char)*s)) s++;
    }

    /* Try pure constant first (if no modifier). */
    if (out->mod == MC_MOD_NONE) {
        expr_p_t ep = {s};
        int64_t val = 0;
        if (ep_bitor(&ep, &val) == 0) {
            ep_ws(&ep);
            if (*ep.p == '\0') {
                out->is_const = 1;
                out->val = val;
                return 0;
            }
        }
    }

    /* Numeric local label: 1b / 1f */
    if (isdigit((unsigned char)*s)) {
        const char *p = s;
        while (isdigit((unsigned char)*p)) p++;
        if ((*p == 'b' || *p == 'f') && (p[1] == '\0' || isspace((unsigned char)p[1]))) {
            out->is_local_num = 1;
            out->local_num = (int)strtol(s, NULL, 10);
            out->local_fwd = (*p == 'f');
            return 0;
        }
    }

    /* Symbol [+|- const] */
    if (isalpha((unsigned char)*s) || *s == '_' || *s == '.') {
        const char *p = s;
        while (isalnum((unsigned char)*p) || *p == '_' || *p == '.' || *p == '$') p++;
        size_t sl = (size_t)(p - s);
        if (sl >= sizeof(out->sym)) sl = sizeof(out->sym) - 1;
        memcpy(out->sym, s, sl);
        out->sym[sl] = '\0';
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '+' || *p == '-') {
            int neg = (*p == '-');
            p++;
            expr_p_t ep = {p};
            int64_t add = 0;
            if (ep_bitor(&ep, &add) != 0) return -1;
            out->val = neg ? -add : add;
        }
        return 0;
    }

    return -1;
}

static int parse_imm(const char *s, int64_t *out) {
    mc_expr_t e;
    if (mc_parse_expr(s, &e) != 0 || !e.is_const) return -1;
    *out = e.val;
    return 0;
}

/* ---------------- Bitmask Immediate Encoder ---------------- */

static uint64_t ror_u64(uint64_t v, unsigned s, unsigned w) {
    s %= w;
    uint64_t m = (w == 64) ? ~0ULL : ((1ULL << w) - 1ULL);
    v &= m;
    return s ? (((v >> s) | (v << (w - s))) & m) : v;
}

int mc_encode_bitmask_imm(uint64_t imm, int sf, unsigned *n_out, unsigned *immr_out, unsigned *imms_out) {
    unsigned reg_size = sf ? 64u : 32u;
    if (!sf) imm &= 0xFFFFFFFFULL;
    uint64_t all_ones = sf ? ~0ULL : 0xFFFFFFFFULL;
    if (imm == 0 || imm == all_ones) return -1;

    /* Find smallest element size esize in {2, 4, 8, 16, 32, 64} that replicates to imm. */
    for (unsigned esize = 2; esize <= reg_size; esize <<= 1) {
        uint64_t mask = (esize == 64) ? ~0ULL : ((1ULL << esize) - 1ULL);
        uint64_t elem = imm & mask;
        uint64_t rep = 0;
        for (unsigned i = 0; i < reg_size; i += esize) rep |= elem << i;
        if (rep != imm) continue;

        /* elem must be a single contiguous run of 1s rotated within esize bits. */
        if (elem == 0 || elem == mask) return -1;
        for (unsigned r = 0; r < esize; r++) {
            uint64_t rot = ror_u64(elem, (esize - r) % esize, esize);
            if ((rot & (rot + 1ULL)) == 0) {
                unsigned ones = 0;
                uint64_t tmp = rot;
                while (tmp) { ones++; tmp >>= 1; }
                unsigned n = (esize == 64) ? 1u : 0u;
                unsigned imms = (esize == 64) ? (ones - 1u)
                                              : (((~(esize - 1u)) << 1) & 0x3Fu) | (ones - 1u);
                *n_out = n;
                *immr_out = r;
                *imms_out = imms;
                return 0;
            }
        }
        return -1;
    }
    return -1;
}

static int parse_shift_mod(const char *s, unsigned *shift_type, int64_t *amt) {
    char tmp[64];
    size_t n = strlen(s);
    if (n >= sizeof(tmp)) return -1;
    strcpy(tmp, s);
    char *p = trim_ws(tmp);
    char *sp = p;
    while (*sp && !isspace((unsigned char)*sp)) sp++;
    if (!*sp) return -1;
    *sp++ = '\0';
    str_lower(p);
    if (strcmp(p, "lsl") == 0) *shift_type = 0;
    else if (strcmp(p, "lsr") == 0) *shift_type = 1;
    else if (strcmp(p, "asr") == 0) *shift_type = 2;
    else if (strcmp(p, "ror") == 0) *shift_type = 3;
    else return -1;
    return parse_imm(sp, amt);
}

static int parse_ext_mod(const char *s, unsigned *option, int64_t *amt) {
    char tmp[64];
    size_t n = strlen(s);
    if (n >= sizeof(tmp)) return -1;
    strcpy(tmp, s);
    char *p = trim_ws(tmp);
    char *sp = p;
    while (*sp && !isspace((unsigned char)*sp)) sp++;
    char *rest = NULL;
    if (*sp) { *sp++ = '\0'; rest = trim_ws(sp); }
    str_lower(p);
    if (strcmp(p, "uxtb") == 0) *option = 0;
    else if (strcmp(p, "uxth") == 0) *option = 1;
    else if (strcmp(p, "uxtw") == 0) *option = 2;
    else if (strcmp(p, "uxtx") == 0 || strcmp(p, "lsl") == 0) *option = 3;
    else if (strcmp(p, "sxtb") == 0) *option = 4;
    else if (strcmp(p, "sxth") == 0) *option = 5;
    else if (strcmp(p, "sxtw") == 0) *option = 6;
    else if (strcmp(p, "sxtx") == 0) *option = 7;
    else return -1;
    if (rest && *rest) return parse_imm(rest, amt);
    *amt = 0;
    return 0;
}

static int encode_mov_imm(int sf, unsigned rd, uint64_t imm, uint32_t *out) {
    if (!sf) imm &= 0xFFFFFFFFULL;
    /* Try MOVZ first. */
    for (unsigned hw = 0; hw < (sf ? 4u : 2u); hw++) {
        uint64_t chunk = (imm >> (hw * 16)) & 0xFFFFULL;
        if ((chunk << (hw * 16)) == imm) {
            *out = ((uint32_t)sf << 31) | 0x52800000u | (hw << 21) | ((uint32_t)chunk << 5) | rd;
            return 0;
        }
    }
    /* Try MOVN. */
    uint64_t inv = (~imm) & (sf ? ~0ULL : 0xFFFFFFFFULL);
    for (unsigned hw = 0; hw < (sf ? 4u : 2u); hw++) {
        uint64_t chunk = (inv >> (hw * 16)) & 0xFFFFULL;
        if ((chunk << (hw * 16)) == inv) {
            *out = ((uint32_t)sf << 31) | 0x12800000u | (hw << 21) | ((uint32_t)chunk << 5) | rd;
            return 0;
        }
    }
    /* Try logical immediate (ORR Xd, XZR, #imm). */
    unsigned n = 0, immr = 0, imms = 0;
    if (mc_encode_bitmask_imm(imm, sf, &n, &immr, &imms) == 0) {
        *out = ((uint32_t)sf << 31) | 0x32000000u | (n << 22) | (immr << 16) | (imms << 10) | (31u << 5) | rd;
        return 0;
    }
    return -1;
}

static uint32_t movw_reloc_type(mc_mod_t mod) {
    switch (mod) {
    case MC_MOD_ABS_G0:    return R_AARCH64_MOVW_UABS_G0;
    case MC_MOD_ABS_G0_NC: return R_AARCH64_MOVW_UABS_G0_NC;
    case MC_MOD_ABS_G1:    return R_AARCH64_MOVW_UABS_G1;
    case MC_MOD_ABS_G1_NC: return R_AARCH64_MOVW_UABS_G1_NC;
    case MC_MOD_ABS_G2:    return R_AARCH64_MOVW_UABS_G2;
    case MC_MOD_ABS_G2_NC: return R_AARCH64_MOVW_UABS_G2_NC;
    case MC_MOD_ABS_G3:    return R_AARCH64_MOVW_UABS_G3;
    default:               return R_AARCH64_NONE;
    }
}

static int encode_addsub(const char *file, int line, int sub, int setf, char *ops[], int nops,
                         uint32_t *out, mc_fixup_t *fixup) {
    if (nops < 3 || nops > 4) return mc_err(file, line, "invalid operand count for add/sub");
    int sf_d = 0, sp_d = 0, sf_n = 0, sp_n = 0;
    int rd = parse_gpr(ops[0], &sf_d, &sp_d);
    int rn = parse_gpr(ops[1], &sf_n, &sp_n);
    if (rd < 0 || rn < 0 || sf_d != sf_n) return mc_err(file, line, "invalid register operand");
    if (setf && sp_d) return mc_err(file, line, "sp not allowed as destination for flag-setting op");

    /* Check immediate form (including :lo12:reloc). */
    mc_expr_t e;
    if (mc_parse_expr(ops[2], &e) == 0 && (e.is_const || e.mod == MC_MOD_LO12)) {
        unsigned sh = 0;
        if (nops == 4) {
            unsigned st = 0;
            int64_t amt = 0;
            if (parse_shift_mod(ops[3], &st, &amt) != 0 || st != 0 || (amt != 0 && amt != 12)) {
                return mc_err(file, line, "invalid shift for add/sub immediate");
            }
            sh = (amt == 12) ? 1u : 0u;
        }
        uint32_t imm12 = 0;
        if (e.is_const) {
            if (e.val < 0 || e.val > 4095) return mc_err(file, line, "immediate out of range [0, 4095]");
            imm12 = (uint32_t)e.val;
        } else {
            if (fixup) {
                fixup->needed = 1;
                fixup->r_type = R_AARCH64_ADD_ABS_LO12_NC;
                fixup->expr = e;
            }
        }
        *out = ((uint32_t)sf_d << 31) | ((uint32_t)sub << 30) | ((uint32_t)setf << 29) |
               0x11000000u | (sh << 22) | (imm12 << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* Register form (shifted or extended). */
    int sf_m = 0, sp_m = 0;
    int rm = parse_gpr(ops[2], &sf_m, &sp_m);
    if (rm < 0 || sp_m) return mc_err(file, line, "invalid operand for add/sub");

    int use_ext = (sp_d || sp_n || sf_m != sf_d);
    if (nops == 4 && !use_ext) {
        unsigned st = 0;
        int64_t amt = 0;
        if (parse_shift_mod(ops[3], &st, &amt) == 0 && st != 3) {
            if (amt < 0 || amt >= (sf_d ? 64 : 32)) return mc_err(file, line, "shift amount out of range");
            *out = ((uint32_t)sf_d << 31) | ((uint32_t)sub << 30) | ((uint32_t)setf << 29) |
                   0x0B000000u | (st << 22) | ((uint32_t)rm << 16) | ((uint32_t)amt << 10) |
                   ((uint32_t)rn << 5) | (uint32_t)rd;
            return 0;
        }
        use_ext = 1;
    }
    if (use_ext) {
        unsigned opt = (sf_m == 1) ? 3u : 2u;
        int64_t amt = 0;
        if (nops == 4) {
            if (parse_ext_mod(ops[3], &opt, &amt) != 0) return mc_err(file, line, "invalid extend modifier");
        }
        if (amt < 0 || amt > 4) return mc_err(file, line, "extend shift amount must be in [0, 4]");
        *out = ((uint32_t)sf_d << 31) | ((uint32_t)sub << 30) | ((uint32_t)setf << 29) |
               0x0B200000u | ((uint32_t)rm << 16) | (opt << 13) | ((uint32_t)amt << 10) |
               ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }
    *out = ((uint32_t)sf_d << 31) | ((uint32_t)sub << 30) | ((uint32_t)setf << 29) |
           0x0B000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
    return 0;
}

static int parse_mem_bracket(const char *s, int *rn_out, int *rm_out, int *rm_sf, unsigned *opt_out,
                             int *has_s_out, mc_expr_t *imm_out, int *has_imm_out) {
    while (*s && isspace((unsigned char)*s)) s++;
    if (*s != '[') return -1;
    const char *end = strchr(s + 1, ']');
    if (!end) return -1;
    char inner[256];
    size_t len = (size_t)(end - (s + 1));
    if (len >= sizeof(inner)) return -1;
    memcpy(inner, s + 1, len);
    inner[len] = '\0';

    char *parts[4];
    int np = split_ops(inner, parts, 4);
    if (np < 1) return -1;
    int sf_n = 0, sp_n = 0;
    int rn = parse_gpr(parts[0], &sf_n, &sp_n);
    if (rn < 0 || sf_n != 1) return -1;
    *rn_out = rn;
    *rm_out = -1;
    *has_imm_out = 0;
    *opt_out = 3;
    *has_s_out = 0;
    memset(imm_out, 0, sizeof(*imm_out));

    if (np == 1) {
        *has_imm_out = 1;
        imm_out->is_const = 1;
        imm_out->val = 0;
        return 0;
    }
    if (mc_parse_expr(parts[1], imm_out) == 0 && (imm_out->is_const || imm_out->mod == MC_MOD_LO12)) {
        *has_imm_out = 1;
        return 0;
    }
    int sf_m = 0, sp_m = 0;
    int rm = parse_gpr(parts[1], &sf_m, &sp_m);
    if (rm < 0 || sp_m) return -1;
    *rm_out = rm;
    *rm_sf = sf_m;
    *opt_out = sf_m ? 3u : 2u;
    if (np == 3) {
        int64_t amt = 0;
        if (parse_ext_mod(parts[2], opt_out, &amt) != 0) return -1;
        *has_s_out = (amt != 0);
        if (amt != 0) {
            imm_out->val = amt; /* store shift for validation */
        }
    }
    return 0;
}

static uint32_t ldst_lo12_reloc(unsigned size, int is_vec128) {
    if (is_vec128) return R_AARCH64_LDST128_ABS_LO12_NC;
    switch (size) {
    case 0: return R_AARCH64_LDST8_ABS_LO12_NC;
    case 1: return R_AARCH64_LDST16_ABS_LO12_NC;
    case 2: return R_AARCH64_LDST32_ABS_LO12_NC;
    case 3: return R_AARCH64_LDST64_ABS_LO12_NC;
    default: return R_AARCH64_NONE;
    }
}

static int encode_ldst_single(const char *file, int line, unsigned size, unsigned opc,
                              int is_unscaled, char *ops[], int nops,
                              uint32_t *out, mc_fixup_t *fixup) {
    if (nops < 2) return mc_err(file, line, "invalid operand count for load/store");
    int qreg = parse_qreg(ops[0]);
    int is_q = (qreg >= 0 && (opc == 0 || opc == 1) && size == 3);
    int sf_t = 0, sp_t = 0;
    int rt = is_q ? qreg : parse_gpr(ops[0], &sf_t, &sp_t);
    if (rt < 0 || (!is_q && sp_t)) return mc_err(file, line, "invalid target register");
    if (is_q) size = 0; /* Q reg encoding uses V=1, size=00, opc=10/11 */
    unsigned vbit = is_q ? 1u : 0u;
    unsigned qopc = is_q ? (opc | 2u) : opc;
    unsigned scale = is_q ? 4u : size;

    /* Literal load: ldr Xt/Wt/ldrsw label */
    if (!is_unscaled && !is_q && ops[1][0] != '[') {
        mc_expr_t e;
        if (mc_parse_expr(ops[1], &e) != 0) return mc_err(file, line, "invalid literal load target");
        unsigned lopc = (opc == 2) ? 2u : (sf_t ? 1u : 0u);
        int64_t imm19 = 0;
        if (e.is_const) {
            if ((e.val & 3) != 0) return mc_err(file, line, "literal offset must be 4-byte aligned");
            imm19 = e.val >> 2;
        } else if (fixup) {
            fixup->needed = 1;
            fixup->r_type = R_AARCH64_LD_PREL_LO19;
            fixup->expr = e;
        }
        *out = (lopc << 30) | 0x18000000u | (((uint32_t)imm19 & 0x7FFFFu) << 5) | (uint32_t)rt;
        return 0;
    }

    int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
    unsigned opt = 0;
    mc_expr_t imm;
    if (parse_mem_bracket(ops[1], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0) {
        return mc_err(file, line, "invalid memory operand");
    }

    /* Post-index: ldr Xt, [Xn], #imm9 */
    if (nops == 3) {
        int64_t off = 0;
        if (parse_imm(ops[2], &off) != 0 || off < -256 || off > 255) {
            return mc_err(file, line, "post-index offset out of range [-256, 255]");
        }
        *out = (size << 30) | 0x38000400u | (vbit << 26) | (qopc << 22) |
               (((uint32_t)off & 0x1FFu) << 12) | ((uint32_t)rn << 5) | (uint32_t)rt;
        return 0;
    }

    /* Pre-index: ldr Xt, [Xn, #imm9]! */
    const char *rbr = strchr(ops[1], ']');
    if (rbr && rbr[1] == '!') {
        if (!has_imm || !imm.is_const || imm.val < -256 || imm.val > 255) {
            return mc_err(file, line, "pre-index offset out of range [-256, 255]");
        }
        *out = (size << 30) | 0x38000C00u | (vbit << 26) | (qopc << 22) |
               (((uint32_t)imm.val & 0x1FFu) << 12) | ((uint32_t)rn << 5) | (uint32_t)rt;
        return 0;
    }

    /* Register offset: ldr Xt, [Xn, Xm/Wm, ext #s] */
    if (rm >= 0) {
        if (has_s && imm.val != (int64_t)scale) {
            return mc_err(file, line, "invalid shift amount for register offset");
        }
        *out = (size << 30) | 0x38200800u | (vbit << 26) | (qopc << 22) |
               ((uint32_t)rm << 16) | (opt << 13) | ((uint32_t)has_s << 12) |
               ((uint32_t)rn << 5) | (uint32_t)rt;
        return 0;
    }

    /* Unscaled offset (ldur/stur) */
    if (is_unscaled) {
        if (!imm.is_const || imm.val < -256 || imm.val > 255) {
            return mc_err(file, line, "unscaled offset out of range [-256, 255]");
        }
        *out = (size << 30) | 0x38000000u | (vbit << 26) | (qopc << 22) |
               (((uint32_t)imm.val & 0x1FFu) << 12) | ((uint32_t)rn << 5) | (uint32_t)rt;
        return 0;
    }

    /* Unsigned scaled immediate (or :lo12: reloc). */
    uint32_t imm12 = 0;
    if (imm.is_const) {
        uint64_t step = 1ULL << scale;
        if (imm.val < 0 || ((uint64_t)imm.val & (step - 1ULL)) != 0 || ((uint64_t)imm.val >> scale) > 4095ULL) {
            return mc_err(file, line, "load/store offset unaligned or out of range");
        }
        imm12 = (uint32_t)((uint64_t)imm.val >> scale);
    } else if (fixup) {
        fixup->needed = 1;
        fixup->r_type = ldst_lo12_reloc(size, is_q);
        fixup->expr = imm;
    }
    *out = (size << 30) | 0x39000000u | (vbit << 26) | (qopc << 22) |
           (imm12 << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
    return 0;
}

static int parse_atomic_ar(const char *mn, size_t base_len, unsigned *ar_out, unsigned *sz_out) {
    const char *suf = mn + base_len;
    unsigned a = 0, r = 0, sz = 3;
    if (*suf == 'a') { a = 1; suf++; }
    if (*suf == 'l') { r = 1; suf++; }
    if (*suf == 'b') { sz = 0; suf++; }
    else if (*suf == 'h') { sz = 1; suf++; }
    if (*suf != '\0') return -1;
    *ar_out = (a << 1) | r;
    *sz_out = sz;
    return 0;
}

int mc_encode_insn(const char *file, int line, const char *mnemonic, const char *operands,
                   uint32_t *insn_out, mc_fixup_t *fixup_out) {
    char mn[64];
    size_t ml = strlen(mnemonic);
    if (ml == 0 || ml >= sizeof(mn)) return mc_err(file, line, "invalid mnemonic");
    memcpy(mn, mnemonic, ml + 1);
    str_lower(mn);

    char opbuf[512];
    strncpy(opbuf, operands ? operands : "", sizeof(opbuf) - 1);
    opbuf[sizeof(opbuf) - 1] = '\0';
    char *ops[6];
    int nops = split_ops(opbuf, ops, 6);

    if (fixup_out) memset(fixup_out, 0, sizeof(*fixup_out));
    uint32_t insn = 0;

    /* Simple zero-operand / system / hint instructions */
    if (strcmp(mn, "nop") == 0)   { *insn_out = 0xD503201Fu; return 0; }
    if (strcmp(mn, "yield") == 0) { *insn_out = 0xD503203Fu; return 0; }
    if (strcmp(mn, "wfe") == 0)   { *insn_out = 0xD503205Fu; return 0; }
    if (strcmp(mn, "wfi") == 0)   { *insn_out = 0xD503207Fu; return 0; }
    if (strcmp(mn, "sev") == 0)   { *insn_out = 0xD503209Fu; return 0; }
    if (strcmp(mn, "sevl") == 0)  { *insn_out = 0xD50320BFu; return 0; }
    if (strcmp(mn, "clrex") == 0) {
        int64_t imm = 15;
        if (nops == 1 && parse_imm(ops[0], &imm) != 0) return mc_err(file, line, "invalid clrex imm");
        *insn_out = 0xD503305Fu | (((uint32_t)imm & 15u) << 8);
        return 0;
    }
    if (strcmp(mn, "isb") == 0) {
        int64_t imm = 15;
        if (nops == 1) {
            if (strcasecmp(ops[0], "sy") == 0) imm = 15;
            else if (parse_imm(ops[0], &imm) != 0) return mc_err(file, line, "invalid isb operand");
        }
        *insn_out = 0xD50330DFu | (((uint32_t)imm & 15u) << 8);
        return 0;
    }
    if (strcmp(mn, "dmb") == 0 || strcmp(mn, "dsb") == 0) {
        int64_t imm = 15;
        if (nops == 1) {
            if (strcasecmp(ops[0], "sy") == 0) imm = 15;
            else if (strcasecmp(ops[0], "st") == 0) imm = 14;
            else if (strcasecmp(ops[0], "ld") == 0) imm = 13;
            else if (strcasecmp(ops[0], "ish") == 0) imm = 11;
            else if (strcasecmp(ops[0], "ishst") == 0) imm = 10;
            else if (strcasecmp(ops[0], "ishld") == 0) imm = 9;
            else if (strcasecmp(ops[0], "nsh") == 0) imm = 7;
            else if (strcasecmp(ops[0], "nshst") == 0) imm = 6;
            else if (strcasecmp(ops[0], "nshld") == 0) imm = 5;
            else if (strcasecmp(ops[0], "osh") == 0) imm = 3;
            else if (strcasecmp(ops[0], "oshst") == 0) imm = 2;
            else if (strcasecmp(ops[0], "oshld") == 0) imm = 1;
            else if (parse_imm(ops[0], &imm) != 0) return mc_err(file, line, "invalid barrier option");
        }
        *insn_out = (strcmp(mn, "dsb") == 0 ? 0xD503309Fu : 0xD50330BFu) | (((uint32_t)imm & 15u) << 8);
        return 0;
    }
    if (strcmp(mn, "svc") == 0 || strcmp(mn, "hvc") == 0 || strcmp(mn, "brk") == 0 || strcmp(mn, "hlt") == 0) {
        int64_t imm = 0;
        if (nops != 1 || parse_imm(ops[0], &imm) != 0 || imm < 0 || imm > 0xFFFF) {
            return mc_err(file, line, "invalid exception immediate");
        }
        uint32_t base = (strcmp(mn, "svc") == 0) ? 0xD4000001u
                      : (strcmp(mn, "hvc") == 0) ? 0xD4000002u
                      : (strcmp(mn, "brk") == 0) ? 0xD4200000u : 0xD4400000u;
        *insn_out = base | ((uint32_t)imm << 5);
        return 0;
    }

    /* ADD / ADDS / SUB / SUBS */
    if (strcmp(mn, "add") == 0 || strcmp(mn, "adds") == 0 || strcmp(mn, "sub") == 0 || strcmp(mn, "subs") == 0) {
        int sub = (mn[0] == 's');
        int setf = (strlen(mn) == 4);
        if (encode_addsub(file, line, sub, setf, ops, nops, &insn, fixup_out) != 0) return -1;
        *insn_out = insn;
        return 0;
    }

    /* CMP / CMN */
    if (strcmp(mn, "cmp") == 0 || strcmp(mn, "cmn") == 0) {
        if (nops < 2 || nops > 3) return mc_err(file, line, "invalid operand count for cmp/cmn");
        int sf = 0, sp = 0;
        if (parse_gpr(ops[0], &sf, &sp) < 0) return mc_err(file, line, "invalid register for cmp/cmn");
        char *aops[4] = {sf ? "xzr" : "wzr", ops[0], ops[1], nops == 3 ? ops[2] : NULL};
        if (encode_addsub(file, line, strcmp(mn, "cmp") == 0, 1, aops, nops + 1, &insn, fixup_out) != 0) return -1;
        *insn_out = insn;
        return 0;
    }

    /* NEG / NEGS */
    if (strcmp(mn, "neg") == 0 || strcmp(mn, "negs") == 0) {
        if (nops < 2 || nops > 3) return mc_err(file, line, "invalid operand count for neg/negs");
        int sf = 0;
        if (parse_gpr(ops[0], &sf, NULL) < 0) return mc_err(file, line, "invalid register for neg");
        char *aops[4] = {ops[0], sf ? "xzr" : "wzr", ops[1], nops == 3 ? ops[2] : NULL};
        if (encode_addsub(file, line, 1, strcmp(mn, "negs") == 0, aops, nops + 1, &insn, fixup_out) != 0) return -1;
        *insn_out = insn;
        return 0;
    }

    /* ADC / ADCS / SBC / SBCS / NGC / NGCS */
    if (strcmp(mn, "adc") == 0 || strcmp(mn, "adcs") == 0 || strcmp(mn, "sbc") == 0 || strcmp(mn, "sbcs") == 0 ||
        strcmp(mn, "ngc") == 0 || strcmp(mn, "ngcs") == 0) {
        int is_ngc = (mn[0] == 'n');
        int sub = is_ngc || (mn[0] == 's');
        int setf = (mn[strlen(mn) - 1] == 's');
        int sf_d = 0, sf_n = 0, sf_m = 0;
        int rd = parse_gpr(ops[0], &sf_d, NULL);
        int rn = is_ngc ? 31 : parse_gpr(ops[1], &sf_n, NULL);
        int rm = is_ngc ? parse_gpr(ops[1], &sf_m, NULL) : parse_gpr(ops[2], &sf_m, NULL);
        if (rd < 0 || rn < 0 || rm < 0 || sf_d != sf_m || (!is_ngc && sf_d != sf_n)) {
            return mc_err(file, line, "invalid operands for adc/sbc/ngc");
        }
        *insn_out = ((uint32_t)sf_d << 31) | ((uint32_t)sub << 30) | ((uint32_t)setf << 29) |
                    0x1A000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* MOV */
    if (strcmp(mn, "mov") == 0) {
        if (nops != 2) return mc_err(file, line, "invalid operand count for mov");
        int sf_d = 0, sp_d = 0;
        int rd = parse_gpr(ops[0], &sf_d, &sp_d);
        if (rd < 0) return mc_err(file, line, "invalid destination for mov");
        int sf_s = 0, sp_s = 0;
        int rs = parse_gpr(ops[1], &sf_s, &sp_s);
        if (rs >= 0) {
            if (sf_d != sf_s) return mc_err(file, line, "mismatched register widths");
            if (sp_d || sp_s) {
                *insn_out = ((uint32_t)sf_d << 31) | 0x11000000u | ((uint32_t)rs << 5) | (uint32_t)rd;
            } else {
                *insn_out = ((uint32_t)sf_d << 31) | 0x2A0003E0u | ((uint32_t)rs << 16) | (uint32_t)rd;
            }
            return 0;
        }
        int64_t imm = 0;
        if (parse_imm(ops[1], &imm) != 0 || encode_mov_imm(sf_d, (unsigned)rd, (uint64_t)imm, &insn) != 0) {
            return mc_err(file, line, "immediate cannot be encoded in mov");
        }
        *insn_out = insn;
        return 0;
    }

    /* MOVZ / MOVN / MOVK */
    if (strcmp(mn, "movz") == 0 || strcmp(mn, "movn") == 0 || strcmp(mn, "movk") == 0) {
        if (nops < 2 || nops > 3) return mc_err(file, line, "invalid operand count for movz/movn/movk");
        int sf = 0, sp = 0;
        int rd = parse_gpr(ops[0], &sf, &sp);
        if (rd < 0 || sp) return mc_err(file, line, "invalid register for movz/movn/movk");
        unsigned sh = 0;
        if (nops == 3) {
            unsigned st = 0;
            int64_t amt = 0;
            if (parse_shift_mod(ops[2], &st, &amt) != 0 || st != 0 || (amt % 16) != 0 ||
                amt < 0 || amt >= (sf ? 64 : 32)) {
                return mc_err(file, line, "invalid shift for movz/movn/movk");
            }
            sh = (unsigned)(amt / 16);
        }
        mc_expr_t e;
        if (mc_parse_expr(ops[1], &e) != 0) return mc_err(file, line, "invalid immediate for movz/movn/movk");
        uint32_t imm16 = 0;
        if (e.is_const) {
            if (e.val < 0 || e.val > 0xFFFF) return mc_err(file, line, "immediate out of range [0, 65535]");
            imm16 = (uint32_t)e.val;
        } else if (fixup_out) {
            fixup_out->needed = 1;
            fixup_out->r_type = movw_reloc_type(e.mod);
            fixup_out->expr = e;
        }
        unsigned opc = (mn[3] == 'n') ? 0u : (mn[3] == 'z') ? 2u : 3u;
        *insn_out = ((uint32_t)sf << 31) | (opc << 29) | 0x12800000u | (sh << 21) | (imm16 << 5) | (uint32_t)rd;
        return 0;
    }

    /* Logical: AND/ORR/EOR/ANDS/BIC/ORN/EON/BICS/TST/MVN */
    if (strcmp(mn, "and") == 0 || strcmp(mn, "orr") == 0 || strcmp(mn, "eor") == 0 || strcmp(mn, "ands") == 0 ||
        strcmp(mn, "bic") == 0 || strcmp(mn, "orn") == 0 || strcmp(mn, "eon") == 0 || strcmp(mn, "bics") == 0 ||
        strcmp(mn, "tst") == 0 || strcmp(mn, "mvn") == 0) {
        int is_tst = (strcmp(mn, "tst") == 0);
        int is_mvn = (strcmp(mn, "mvn") == 0);
        char *lops[4];
        int ln = nops;
        if (is_tst) {
            int sf = 0;
            if (nops < 2 || parse_gpr(ops[0], &sf, NULL) < 0) return mc_err(file, line, "invalid tst operand");
            lops[0] = sf ? "xzr" : "wzr";
            for (int i = 0; i < nops && i < 3; i++) lops[i + 1] = ops[i];
            ln = nops + 1;
        } else if (is_mvn) {
            int sf = 0;
            if (nops < 2 || parse_gpr(ops[0], &sf, NULL) < 0) return mc_err(file, line, "invalid mvn operand");
            lops[0] = ops[0];
            lops[1] = sf ? "xzr" : "wzr";
            for (int i = 1; i < nops && i < 3; i++) lops[i + 1] = ops[i];
            ln = nops + 1;
        } else {
            for (int i = 0; i < nops; i++) lops[i] = ops[i];
        }
        unsigned opc = 0, nbit = 0;
        if (strcmp(mn, "and") == 0) { opc = 0; nbit = 0; }
        else if (strcmp(mn, "bic") == 0) { opc = 0; nbit = 1; }
        else if (strcmp(mn, "orr") == 0) { opc = 1; nbit = 0; }
        else if (strcmp(mn, "orn") == 0 || is_mvn) { opc = 1; nbit = 1; }
        else if (strcmp(mn, "eor") == 0) { opc = 2; nbit = 0; }
        else if (strcmp(mn, "eon") == 0) { opc = 2; nbit = 1; }
        else if (strcmp(mn, "ands") == 0 || is_tst) { opc = 3; nbit = 0; }
        else if (strcmp(mn, "bics") == 0) { opc = 3; nbit = 1; }

        if (ln < 3) return mc_err(file, line, "invalid operand count for logical op");
        int sf_d = 0, sp_d = 0, sf_n = 0, sp_n = 0;
        int rd = parse_gpr(lops[0], &sf_d, &sp_d);
        int rn = parse_gpr(lops[1], &sf_n, &sp_n);
        if (rd < 0 || rn < 0 || sf_d != sf_n || sp_n) return mc_err(file, line, "invalid register operand");

        int64_t imm = 0;
        if (!nbit && ln == 3 && parse_imm(lops[2], &imm) == 0) {
            unsigned n = 0, immr = 0, imms = 0;
            if (mc_encode_bitmask_imm((uint64_t)imm, sf_d, &n, &immr, &imms) != 0) {
                return mc_err(file, line, "logical immediate out of range");
            }
            *insn_out = ((uint32_t)sf_d << 31) | (opc << 29) | 0x12000000u |
                        (n << 22) | (immr << 16) | (imms << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
            return 0;
        }
        int sf_m = 0, sp_m = 0;
        int rm = parse_gpr(lops[2], &sf_m, &sp_m);
        if (rm < 0 || sf_m != sf_d || sp_m || sp_d) return mc_err(file, line, "invalid register operand");
        unsigned st = 0;
        int64_t amt = 0;
        if (ln == 4) {
            if (parse_shift_mod(lops[3], &st, &amt) != 0 || amt < 0 || amt >= (sf_d ? 64 : 32)) {
                return mc_err(file, line, "invalid shift for logical op");
            }
        }
        *insn_out = ((uint32_t)sf_d << 31) | (opc << 29) | 0x0A000000u | (st << 22) | (nbit << 21) |
                    ((uint32_t)rm << 16) | ((uint32_t)amt << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* Bitfield: SBFM/BFM/UBFM & aliases */
    if (strcmp(mn, "sbfm") == 0 || strcmp(mn, "bfm") == 0 || strcmp(mn, "ubfm") == 0 ||
        strcmp(mn, "sbfx") == 0 || strcmp(mn, "ubfx") == 0 || strcmp(mn, "bfxil") == 0 ||
        strcmp(mn, "sbfiz") == 0 || strcmp(mn, "ubfiz") == 0 || strcmp(mn, "bfi") == 0 ||
        strcmp(mn, "bfc") == 0 ||
        strcmp(mn, "sxtb") == 0 || strcmp(mn, "sxth") == 0 || strcmp(mn, "sxtw") == 0 ||
        strcmp(mn, "uxtb") == 0 || strcmp(mn, "uxth") == 0) {
        int sf = 0, sf_n = 0;
        int rd = parse_gpr(ops[0], &sf, NULL);
        int is_bfc = (strcmp(mn, "bfc") == 0);
        int rn = is_bfc ? 31 : parse_gpr(ops[1], &sf_n, NULL);
        if (rd < 0 || rn < 0) return mc_err(file, line, "invalid register for bitfield");
        unsigned opc = 0, immr = 0, imms = 0;
        unsigned width = sf ? 64u : 32u;
        if (strcmp(mn, "sxtb") == 0) { opc = 0; immr = 0; imms = 7; }
        else if (strcmp(mn, "sxth") == 0) { opc = 0; immr = 0; imms = 15; }
        else if (strcmp(mn, "sxtw") == 0) { opc = 0; immr = 0; imms = 31; }
        else if (strcmp(mn, "uxtb") == 0) { opc = 2; immr = 0; imms = 7; }
        else if (strcmp(mn, "uxth") == 0) { opc = 2; immr = 0; imms = 15; }
        else if (is_bfc) {
            int64_t a = 0, b = 0;
            if (nops != 3 || parse_imm(ops[1], &a) != 0 || parse_imm(ops[2], &b) != 0 ||
                a < 0 || a >= width || b < 1 || a + b > width) {
                return mc_err(file, line, "invalid bfc operands");
            }
            opc = 1u;
            immr = (unsigned)((-a) & (width - 1));
            imms = (unsigned)(b - 1);
        } else {
            int64_t a = 0, b = 0;
            if (nops != 4 || parse_imm(ops[2], &a) != 0 || parse_imm(ops[3], &b) != 0) {
                return mc_err(file, line, "invalid bitfield immediates");
            }
            if (strcmp(mn, "sbfm") == 0 || strcmp(mn, "bfm") == 0 || strcmp(mn, "ubfm") == 0) {
                opc = (mn[0] == 's') ? 0u : (mn[0] == 'b') ? 1u : 2u;
                if (a < 0 || a >= width || b < 0 || b >= width) return mc_err(file, line, "bitfield index out of range");
                immr = (unsigned)a; imms = (unsigned)b;
            } else if (strcmp(mn, "sbfx") == 0 || strcmp(mn, "ubfx") == 0 || strcmp(mn, "bfxil") == 0) {
                opc = (mn[0] == 's') ? 0u : (mn[0] == 'b') ? 1u : 2u;
                if (a < 0 || b < 1 || a + b > width) return mc_err(file, line, "bitfield width out of range");
                immr = (unsigned)a; imms = (unsigned)(a + b - 1);
            } else { /* sbfiz / ubfiz / bfi */
                opc = (mn[0] == 's') ? 0u : (mn[0] == 'b') ? 1u : 2u;
                if (a < 0 || a >= width || b < 1 || a + b > width) return mc_err(file, line, "bitfield width out of range");
                immr = (unsigned)((-a) & (width - 1)); imms = (unsigned)(b - 1);
            }
        }
        *insn_out = ((uint32_t)sf << 31) | (opc << 29) | 0x13000000u | ((uint32_t)sf << 22) |
                    (immr << 16) | (imms << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* LSL / LSR / ASR / ROR (immediate or register) */
    if (strcmp(mn, "lsl") == 0 || strcmp(mn, "lsr") == 0 || strcmp(mn, "asr") == 0 || strcmp(mn, "ror") == 0) {
        if (nops != 3) return mc_err(file, line, "invalid operand count for shift");
        int sf = 0, sf_n = 0;
        int rd = parse_gpr(ops[0], &sf, NULL);
        int rn = parse_gpr(ops[1], &sf_n, NULL);
        if (rd < 0 || rn < 0 || sf != sf_n) return mc_err(file, line, "invalid register for shift");
        int64_t sh = 0;
        if (parse_imm(ops[2], &sh) == 0) {
            unsigned width = sf ? 64u : 32u;
            if (sh < 0 || sh >= width) return mc_err(file, line, "shift immediate out of range");
            if (strcmp(mn, "lsl") == 0) {
                unsigned immr = (unsigned)((-sh) & (width - 1));
                unsigned imms = (unsigned)(width - 1 - sh);
                *insn_out = ((uint32_t)sf << 31) | 0x53000000u | ((uint32_t)sf << 22) |
                            (immr << 16) | (imms << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
            } else if (strcmp(mn, "lsr") == 0) {
                *insn_out = ((uint32_t)sf << 31) | 0x53000000u | ((uint32_t)sf << 22) |
                            ((uint32_t)sh << 16) | ((width - 1) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
            } else if (strcmp(mn, "asr") == 0) {
                *insn_out = ((uint32_t)sf << 31) | 0x13000000u | ((uint32_t)sf << 22) |
                            ((uint32_t)sh << 16) | ((width - 1) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
            } else { /* ror -> extr */
                *insn_out = ((uint32_t)sf << 31) | 0x13800000u | ((uint32_t)sf << 22) |
                            ((uint32_t)rn << 16) | ((uint32_t)sh << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
            }
            return 0;
        }
        int sf_m = 0;
        int rm = parse_gpr(ops[2], &sf_m, NULL);
        if (rm < 0 || sf_m != sf) return mc_err(file, line, "invalid shift register");
        unsigned op2 = (strcmp(mn, "lsl") == 0) ? 8u : (strcmp(mn, "lsr") == 0) ? 9u : (strcmp(mn, "asr") == 0) ? 10u : 11u;
        *insn_out = ((uint32_t)sf << 31) | 0x1AC00000u | ((uint32_t)rm << 16) | (op2 << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* LSLV / LSRV / ASRV / RORV / UDIV / SDIV */
    if (strcmp(mn, "lslv") == 0 || strcmp(mn, "lsrv") == 0 || strcmp(mn, "asrv") == 0 || strcmp(mn, "rorv") == 0 ||
        strcmp(mn, "udiv") == 0 || strcmp(mn, "sdiv") == 0) {
        if (nops != 3) return mc_err(file, line, "invalid operand count");
        int sf = 0, sf_n = 0, sf_m = 0;
        int rd = parse_gpr(ops[0], &sf, NULL);
        int rn = parse_gpr(ops[1], &sf_n, NULL);
        int rm = parse_gpr(ops[2], &sf_m, NULL);
        if (rd < 0 || rn < 0 || rm < 0 || sf != sf_n || sf != sf_m) return mc_err(file, line, "invalid registers");
        unsigned op2 = (strcmp(mn, "udiv") == 0) ? 2u : (strcmp(mn, "sdiv") == 0) ? 3u
                     : (strcmp(mn, "lslv") == 0) ? 8u : (strcmp(mn, "lsrv") == 0) ? 9u
                     : (strcmp(mn, "asrv") == 0) ? 10u : 11u;
        *insn_out = ((uint32_t)sf << 31) | 0x1AC00000u | ((uint32_t)rm << 16) | (op2 << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* EXTR */
    if (strcmp(mn, "extr") == 0) {
        int sf = 0, sf_n = 0, sf_m = 0;
        int64_t lsb = 0;
        if (nops != 4) return mc_err(file, line, "invalid operand count for extr");
        int rd = parse_gpr(ops[0], &sf, NULL);
        int rn = parse_gpr(ops[1], &sf_n, NULL);
        int rm = parse_gpr(ops[2], &sf_m, NULL);
        if (rd < 0 || rn < 0 || rm < 0 || sf != sf_n || sf != sf_m || parse_imm(ops[3], &lsb) != 0 ||
            lsb < 0 || lsb >= (sf ? 64 : 32)) {
            return mc_err(file, line, "invalid extr operands");
        }
        *insn_out = ((uint32_t)sf << 31) | 0x13800000u | ((uint32_t)sf << 22) |
                    ((uint32_t)rm << 16) | ((uint32_t)lsb << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* 1-source: RBIT/REV16/REV32/REV/REV64/CLZ/CLS */
    if (strcmp(mn, "rbit") == 0 || strcmp(mn, "rev16") == 0 || strcmp(mn, "rev32") == 0 ||
        strcmp(mn, "rev64") == 0 || strcmp(mn, "rev") == 0 || strcmp(mn, "clz") == 0 || strcmp(mn, "cls") == 0) {
        if (nops != 2) return mc_err(file, line, "invalid operand count");
        int sf = 0, sf_n = 0;
        int rd = parse_gpr(ops[0], &sf, NULL);
        int rn = parse_gpr(ops[1], &sf_n, NULL);
        if (rd < 0 || rn < 0 || sf != sf_n) return mc_err(file, line, "invalid registers");
        unsigned op = (strcmp(mn, "rbit") == 0) ? 0u : (strcmp(mn, "rev16") == 0) ? 1u
                    : (strcmp(mn, "rev32") == 0) ? 2u : (strcmp(mn, "rev64") == 0) ? 3u
                    : (strcmp(mn, "rev") == 0) ? (sf ? 3u : 2u)
                    : (strcmp(mn, "clz") == 0) ? 4u : 5u;
        *insn_out = ((uint32_t)sf << 31) | 0x5AC00000u | (op << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* 3-source multiply */
    if (strcmp(mn, "madd") == 0 || strcmp(mn, "msub") == 0 || strcmp(mn, "mul") == 0 || strcmp(mn, "mneg") == 0 ||
        strcmp(mn, "smaddl") == 0 || strcmp(mn, "smsubl") == 0 || strcmp(mn, "smnegl") == 0 || strcmp(mn, "smull") == 0 ||
        strcmp(mn, "umaddl") == 0 || strcmp(mn, "umsubl") == 0 || strcmp(mn, "umnegl") == 0 || strcmp(mn, "umull") == 0 ||
        strcmp(mn, "smulh") == 0 || strcmp(mn, "umulh") == 0) {
        int sf = 0;
        int rd = parse_gpr(ops[0], &sf, NULL);
        if (rd < 0) return mc_err(file, line, "invalid destination register");
        if (strcmp(mn, "madd") == 0 || strcmp(mn, "msub") == 0) {
            if (nops != 4) return mc_err(file, line, "madd/msub requires 4 operands");
            int rn = parse_gpr(ops[1], NULL, NULL);
            int rm = parse_gpr(ops[2], NULL, NULL);
            int ra = parse_gpr(ops[3], NULL, NULL);
            uint32_t o0 = (mn[1] == 's') ? 1u : 0u;
            *insn_out = ((uint32_t)sf << 31) | 0x1B000000u | ((uint32_t)rm << 16) | (o0 << 15) |
                        ((uint32_t)ra << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
            return 0;
        }
        if (strcmp(mn, "mul") == 0 || strcmp(mn, "mneg") == 0) {
            if (nops != 3) return mc_err(file, line, "mul/mneg requires 3 operands");
            int rn = parse_gpr(ops[1], NULL, NULL);
            int rm = parse_gpr(ops[2], NULL, NULL);
            uint32_t o0 = (mn[1] == 'n') ? 1u : 0u;
            *insn_out = ((uint32_t)sf << 31) | 0x1B000000u | ((uint32_t)rm << 16) | (o0 << 15) |
                        (31u << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
            return 0;
        }
        if (strcmp(mn, "smulh") == 0 || strcmp(mn, "umulh") == 0) {
            if (nops != 3) return mc_err(file, line, "smulh/umulh requires 3 operands");
            int rn = parse_gpr(ops[1], NULL, NULL);
            int rm = parse_gpr(ops[2], NULL, NULL);
            unsigned op31 = (mn[0] == 's') ? 2u : 6u;
            *insn_out = 0x9B007C00u | (op31 << 21) | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
            return 0;
        }
        unsigned op31 = (mn[0] == 's') ? 1u : 5u;
        int is_alias = (strcmp(mn, "smull") == 0 || strcmp(mn, "umull") == 0 ||
                        strcmp(mn, "smnegl") == 0 || strcmp(mn, "umnegl") == 0);
        int is_neg = (strcmp(mn, "smnegl") == 0 || strcmp(mn, "umnegl") == 0);
        int rn = parse_gpr(ops[1], NULL, NULL);
        int rm = parse_gpr(ops[2], NULL, NULL);
        int ra = is_alias ? 31 : parse_gpr(ops[3], NULL, NULL);
        uint32_t o0 = (is_neg || (!is_alias && mn[2] == 's')) ? 1u : 0u;
        *insn_out = 0x9B000000u | (op31 << 21) | ((uint32_t)rm << 16) | (o0 << 15) |
                    ((uint32_t)ra << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* CSEL/CSINC/CSINV/CSNEG & aliases */
    if (strcmp(mn, "csel") == 0 || strcmp(mn, "csinc") == 0 || strcmp(mn, "csinv") == 0 || strcmp(mn, "csneg") == 0 ||
        strcmp(mn, "cset") == 0 || strcmp(mn, "csetm") == 0 || strcmp(mn, "cinc") == 0 || strcmp(mn, "cinv") == 0 || strcmp(mn, "cneg") == 0) {
        int sf = 0;
        int rd = parse_gpr(ops[0], &sf, NULL);
        if (rd < 0) return mc_err(file, line, "invalid register for condsel");
        if (strcmp(mn, "cset") == 0 || strcmp(mn, "csetm") == 0) {
            int cond = parse_cond(ops[1]);
            if (cond < 0) return mc_err(file, line, "invalid condition");
            unsigned op = (strcmp(mn, "csetm") == 0) ? 1u : 0u;
            unsigned o2 = (strcmp(mn, "cset") == 0) ? 1u : 0u;
            *insn_out = ((uint32_t)sf << 31) | (op << 30) | 0x1A800000u | (31u << 16) |
                        (((unsigned)cond ^ 1u) << 12) | (o2 << 10) | (31u << 5) | (uint32_t)rd;
            return 0;
        }
        if (strcmp(mn, "cinc") == 0 || strcmp(mn, "cinv") == 0 || strcmp(mn, "cneg") == 0) {
            int rn = parse_gpr(ops[1], NULL, NULL);
            int cond = parse_cond(ops[2]);
            if (rn < 0 || cond < 0) return mc_err(file, line, "invalid operands for cinc/cinv/cneg");
            unsigned op = (strcmp(mn, "cinc") == 0) ? 0u : 1u;
            unsigned o2 = (strcmp(mn, "cinv") == 0) ? 0u : 1u;
            *insn_out = ((uint32_t)sf << 31) | (op << 30) | 0x1A800000u | ((uint32_t)rn << 16) |
                        (((unsigned)cond ^ 1u) << 12) | (o2 << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
            return 0;
        }
        int rn = parse_gpr(ops[1], NULL, NULL);
        int rm = parse_gpr(ops[2], NULL, NULL);
        int cond = parse_cond(ops[3]);
        if (rn < 0 || rm < 0 || cond < 0) return mc_err(file, line, "invalid operands for csel*");
        unsigned op = (strcmp(mn, "csinv") == 0 || strcmp(mn, "csneg") == 0) ? 1u : 0u;
        unsigned o2 = (strcmp(mn, "csinc") == 0 || strcmp(mn, "csneg") == 0) ? 1u : 0u;
        *insn_out = ((uint32_t)sf << 31) | (op << 30) | 0x1A800000u | ((uint32_t)rm << 16) |
                    ((unsigned)cond << 12) | (o2 << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
        return 0;
    }

    /* CCMP / CCMN */
    if (strcmp(mn, "ccmp") == 0 || strcmp(mn, "ccmn") == 0) {
        if (nops != 4) return mc_err(file, line, "ccmp/ccmn requires 4 operands");
        int sf = 0;
        int rn = parse_gpr(ops[0], &sf, NULL);
        int64_t nzcv = 0;
        int cond = parse_cond(ops[3]);
        if (rn < 0 || parse_imm(ops[2], &nzcv) != 0 || cond < 0) return mc_err(file, line, "invalid ccmp/ccmn operands");
        unsigned sub = (mn[3] == 'p') ? 1u : 0u;
        int64_t imm5 = 0;
        if (parse_imm(ops[1], &imm5) == 0) {
            *insn_out = ((uint32_t)sf << 31) | (sub << 30) | 0x3A400800u |
                        (((uint32_t)imm5 & 31u) << 16) | ((unsigned)cond << 12) | ((uint32_t)rn << 5) | ((uint32_t)nzcv & 15u);
        } else {
            int rm = parse_gpr(ops[1], NULL, NULL);
            if (rm < 0) return mc_err(file, line, "invalid ccmp/ccmn operand");
            *insn_out = ((uint32_t)sf << 31) | (sub << 30) | 0x3A400000u |
                        ((uint32_t)rm << 16) | ((unsigned)cond << 12) | ((uint32_t)rn << 5) | ((uint32_t)nzcv & 15u);
        }
        return 0;
    }

    /* ADR / ADRP */
    if (strcmp(mn, "adr") == 0 || strcmp(mn, "adrp") == 0) {
        if (nops != 2) return mc_err(file, line, "invalid operand count for adr/adrp");
        int is_adrp = (strcmp(mn, "adrp") == 0);
        int rd = parse_gpr(ops[0], NULL, NULL);
        if (rd < 0) return mc_err(file, line, "invalid register for adr/adrp");
        mc_expr_t e;
        if (mc_parse_expr(ops[1], &e) != 0) return mc_err(file, line, "invalid target for adr/adrp");
        int64_t imm21 = 0;
        if (e.is_const) {
            if (is_adrp) {
                if ((e.val & 0xFFF) != 0) return mc_err(file, line, "adrp offset must be 4096-byte aligned");
                imm21 = e.val >> 12;
            } else {
                imm21 = e.val;
            }
        } else if (fixup_out) {
            fixup_out->needed = 1;
            fixup_out->r_type = is_adrp ? R_AARCH64_ADR_PREL_PG_HI21 : R_AARCH64_ADR_PREL_LO21;
            fixup_out->expr = e;
        }
        uint32_t immlo = (uint32_t)imm21 & 3u;
        uint32_t immhi = ((uint32_t)imm21 >> 2) & 0x7FFFFu;
        *insn_out = ((uint32_t)is_adrp << 31) | (immlo << 29) | 0x10000000u | (immhi << 5) | (uint32_t)rd;
        return 0;
    }

    /* B / BL */
    if (strcmp(mn, "b") == 0 || strcmp(mn, "bl") == 0) {
        if (nops != 1) return mc_err(file, line, "invalid operand count for b/bl");
        int is_bl = (mn[1] == 'l');
        mc_expr_t e;
        if (mc_parse_expr(ops[0], &e) != 0) return mc_err(file, line, "invalid branch target");
        int64_t imm26 = 0;
        if (e.is_const) {
            if ((e.val & 3) != 0) return mc_err(file, line, "branch offset must be 4-byte aligned");
            imm26 = e.val >> 2;
        } else if (fixup_out) {
            fixup_out->needed = 1;
            fixup_out->r_type = is_bl ? R_AARCH64_CALL26 : R_AARCH64_JUMP26;
            fixup_out->expr = e;
        }
        *insn_out = ((uint32_t)is_bl << 31) | 0x14000000u | ((uint32_t)imm26 & 0x3FFFFFFu);
        return 0;
    }

    /* B.cond */
    if (strncmp(mn, "b.", 2) == 0) {
        int cond = parse_cond(mn + 2);
        if (cond < 0 || nops != 1) return mc_err(file, line, "invalid b.cond");
        mc_expr_t e;
        if (mc_parse_expr(ops[0], &e) != 0) return mc_err(file, line, "invalid branch target");
        int64_t imm19 = 0;
        if (e.is_const) {
            if ((e.val & 3) != 0) return mc_err(file, line, "branch offset must be 4-byte aligned");
            imm19 = e.val >> 2;
        } else if (fixup_out) {
            fixup_out->needed = 1;
            fixup_out->r_type = R_AARCH64_CONDBR19;
            fixup_out->expr = e;
        }
        *insn_out = 0x54000000u | (((uint32_t)imm19 & 0x7FFFFu) << 5) | (unsigned)cond;
        return 0;
    }

    /* CBZ / CBNZ */
    if (strcmp(mn, "cbz") == 0 || strcmp(mn, "cbnz") == 0) {
        if (nops != 2) return mc_err(file, line, "invalid operand count for cbz/cbnz");
        int sf = 0;
        int rt = parse_gpr(ops[0], &sf, NULL);
        if (rt < 0) return mc_err(file, line, "invalid register for cbz/cbnz");
        mc_expr_t e;
        if (mc_parse_expr(ops[1], &e) != 0) return mc_err(file, line, "invalid branch target");
        int64_t imm19 = 0;
        if (e.is_const) {
            if ((e.val & 3) != 0) return mc_err(file, line, "branch offset must be 4-byte aligned");
            imm19 = e.val >> 2;
        } else if (fixup_out) {
            fixup_out->needed = 1;
            fixup_out->r_type = R_AARCH64_CONDBR19;
            fixup_out->expr = e;
        }
        unsigned nz = (strcmp(mn, "cbnz") == 0) ? 1u : 0u;
        *insn_out = ((uint32_t)sf << 31) | 0x34000000u | (nz << 24) | (((uint32_t)imm19 & 0x7FFFFu) << 5) | (uint32_t)rt;
        return 0;
    }

    /* TBZ / TBNZ */
    if (strcmp(mn, "tbz") == 0 || strcmp(mn, "tbnz") == 0) {
        if (nops != 3) return mc_err(file, line, "invalid operand count for tbz/tbnz");
        int sf = 0;
        int rt = parse_gpr(ops[0], &sf, NULL);
        int64_t bit = 0;
        if (rt < 0 || parse_imm(ops[1], &bit) != 0 || bit < 0 || bit >= (sf ? 64 : 32)) {
            return mc_err(file, line, "invalid bit position for tbz/tbnz");
        }
        mc_expr_t e;
        if (mc_parse_expr(ops[2], &e) != 0) return mc_err(file, line, "invalid branch target");
        int64_t imm14 = 0;
        if (e.is_const) {
            if ((e.val & 3) != 0) return mc_err(file, line, "branch offset must be 4-byte aligned");
            imm14 = e.val >> 2;
        } else if (fixup_out) {
            fixup_out->needed = 1;
            fixup_out->r_type = R_AARCH64_TSTBR14;
            fixup_out->expr = e;
        }
        unsigned nz = (strcmp(mn, "tbnz") == 0) ? 1u : 0u;
        *insn_out = (((uint32_t)bit >> 5) << 31) | 0x36000000u | (nz << 24) |
                    (((uint32_t)bit & 31u) << 19) | (((uint32_t)imm14 & 0x3FFFu) << 5) | (uint32_t)rt;
        return 0;
    }

    /* BR / BLR / RET */
    if (strcmp(mn, "br") == 0 || strcmp(mn, "blr") == 0 || strcmp(mn, "ret") == 0) {
        int rn = 30;
        if (nops == 1) {
            int sf = 0;
            rn = parse_gpr(ops[0], &sf, NULL);
            if (rn < 0 || sf != 1) return mc_err(file, line, "invalid register for br/blr/ret");
        } else if (strcmp(mn, "ret") != 0) {
            return mc_err(file, line, "br/blr requires a register operand");
        }
        uint32_t base = (strcmp(mn, "br") == 0) ? 0xD61F0000u : (strcmp(mn, "blr") == 0) ? 0xD63F0000u : 0xD65F0000u;
        *insn_out = base | ((uint32_t)rn << 5);
        return 0;
    }

    /* Single load/store */
    if (strcmp(mn, "ldr") == 0 || strcmp(mn, "str") == 0 || strcmp(mn, "ldur") == 0 || strcmp(mn, "stur") == 0 ||
        strcmp(mn, "ldrb") == 0 || strcmp(mn, "strb") == 0 || strcmp(mn, "ldurb") == 0 || strcmp(mn, "sturb") == 0 ||
        strcmp(mn, "ldrh") == 0 || strcmp(mn, "strh") == 0 || strcmp(mn, "ldurh") == 0 || strcmp(mn, "sturh") == 0 ||
        strcmp(mn, "ldrsb") == 0 || strcmp(mn, "ldrsh") == 0 || strcmp(mn, "ldrsw") == 0 ||
        strcmp(mn, "ldursb") == 0 || strcmp(mn, "ldursh") == 0 || strcmp(mn, "ldursw") == 0) {
        int sf_t = 0;
        parse_gpr(ops[0], &sf_t, NULL);
        int is_unscaled = (strncmp(mn, "ldur", 4) == 0 || strncmp(mn, "stur", 4) == 0);
        int is_store = (mn[0] == 's');
        unsigned size = 3, opc = is_store ? 0u : 1u;
        if (strstr(mn, "sb")) { size = 0; opc = sf_t ? 2u : 3u; }
        else if (strstr(mn, "sh")) { size = 1; opc = sf_t ? 2u : 3u; }
        else if (strstr(mn, "sw")) { size = 2; opc = 2u; }
        else if (mn[strlen(mn) - 1] == 'b') size = 0;
        else if (mn[strlen(mn) - 1] == 'h') size = 1;
        else size = (parse_qreg(ops[0]) >= 0) ? 3u : (sf_t ? 3u : 2u);
        if (encode_ldst_single(file, line, size, opc, is_unscaled, ops, nops, &insn, fixup_out) != 0) return -1;
        *insn_out = insn;
        return 0;
    }

    /* LDP / STP / LDPSW / LDNP / STNP */
    if (strcmp(mn, "ldp") == 0 || strcmp(mn, "stp") == 0 || strcmp(mn, "ldpsw") == 0 ||
        strcmp(mn, "ldnp") == 0 || strcmp(mn, "stnp") == 0) {
        if (nops < 3 || nops > 4) return mc_err(file, line, "invalid operand count for ldp/stp");
        int sf = 0;
        int rt = parse_gpr(ops[0], &sf, NULL);
        int rt2 = parse_gpr(ops[1], NULL, NULL);
        if (rt < 0 || rt2 < 0) return mc_err(file, line, "invalid register for ldp/stp");
        int is_sw = (strcmp(mn, "ldpsw") == 0);
        unsigned opc = is_sw ? 1u : (sf ? 2u : 0u);
        unsigned scale = is_sw ? 2u : (sf ? 3u : 2u);
        int is_load = (mn[0] == 'l');
        int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
        unsigned opt = 0, mode = 2u;
        mc_expr_t imm;
        if (parse_mem_bracket(ops[2], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0 || rm >= 0) {
            return mc_err(file, line, "invalid memory operand for ldp/stp");
        }
        int64_t off = imm.val;
        const char *rbr = strchr(ops[2], ']');
        if (nops == 4) {
            mode = 1u;
            if (parse_imm(ops[3], &off) != 0) return mc_err(file, line, "invalid post-index offset");
        } else if (rbr && rbr[1] == '!') {
            mode = 3u;
        } else if (mn[2] == 'n') {
            mode = 0u;
        }
        int64_t step = 1LL << scale;
        if ((off & (step - 1)) != 0 || (off >> scale) < -64 || (off >> scale) > 63) {
            return mc_err(file, line, "ldp/stp offset unaligned or out of range");
        }
        *insn_out = (opc << 30) | 0x28000000u | (mode << 23) | ((uint32_t)is_load << 22) |
                    (((uint32_t)(off >> scale) & 0x7Fu) << 15) | ((uint32_t)rt2 << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
        return 0;
    }

    /* PRFM */
    if (strcmp(mn, "prfm") == 0) {
        if (nops != 2) return mc_err(file, line, "invalid operand count for prfm");
        int64_t prf = 0;
        if (strcasecmp(ops[0], "pldl1keep") == 0) prf = 0;
        else if (strcasecmp(ops[0], "pldl1strm") == 0) prf = 1;
        else if (strcasecmp(ops[0], "pldl2keep") == 0) prf = 2;
        else if (strcasecmp(ops[0], "pldl2strm") == 0) prf = 3;
        else if (strcasecmp(ops[0], "pstl1keep") == 0) prf = 16;
        else if (strcasecmp(ops[0], "pstl1strm") == 0) prf = 17;
        else if (strcasecmp(ops[0], "pstl2keep") == 0) prf = 18;
        else if (strcasecmp(ops[0], "pstl2strm") == 0) prf = 19;
        else if (parse_imm(ops[0], &prf) != 0) return mc_err(file, line, "invalid prfm op");
        int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
        unsigned opt = 0;
        mc_expr_t imm;
        if (parse_mem_bracket(ops[1], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0) {
            return mc_err(file, line, "invalid memory operand for prfm");
        }
        if (rm >= 0) {
            *insn_out = 0xF8A00800u | ((uint32_t)rm << 16) | (opt << 13) | ((uint32_t)has_s << 12) |
                        ((uint32_t)rn << 5) | ((uint32_t)prf & 31u);
        } else {
            *insn_out = 0xF9800000u | (((uint32_t)(imm.val >> 3) & 0xFFFu) << 10) |
                        ((uint32_t)rn << 5) | ((uint32_t)prf & 31u);
        }
        return 0;
    }

    /* Exclusive pairs: LDXP/LDAXP/STXP/STLXP */
    if (strcmp(mn, "ldxp") == 0 || strcmp(mn, "ldaxp") == 0 || strcmp(mn, "stxp") == 0 || strcmp(mn, "stlxp") == 0) {
        int is_load = (mn[0] == 'l');
        int is_acqrel = (mn[2] == 'a' || mn[2] == 'l');
        int sf = 0;
        int rt = parse_gpr(ops[is_load ? 0 : 1], &sf, NULL);
        int rt2 = parse_gpr(ops[is_load ? 1 : 2], NULL, NULL);
        int rs = is_load ? 31 : parse_gpr(ops[0], NULL, NULL);
        int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
        unsigned opt = 0;
        mc_expr_t imm;
        if (parse_mem_bracket(ops[nops - 1], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0) {
            return mc_err(file, line, "invalid memory operand");
        }
        unsigned size = sf ? 3u : 2u;
        *insn_out = (size << 30) | 0x08200000u | ((uint32_t)is_load << 22) | ((uint32_t)rs << 16) |
                    ((uint32_t)is_acqrel << 15) | ((uint32_t)rt2 << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
        return 0;
    }

    /* LDAPR (B/H/W/X) */
    if (strcmp(mn, "ldapr") == 0 || strcmp(mn, "ldaprb") == 0 || strcmp(mn, "ldaprh") == 0) {
        char last = mn[strlen(mn) - 1];
        int sf = 0;
        int rt = parse_gpr(ops[0], &sf, NULL);
        unsigned size = (last == 'b') ? 0u : (last == 'h') ? 1u : (sf ? 3u : 2u);
        int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
        unsigned opt = 0;
        mc_expr_t imm;
        if (parse_mem_bracket(ops[1], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0) {
            return mc_err(file, line, "invalid memory operand");
        }
        *insn_out = (size << 30) | 0x38BFC000u | ((uint32_t)rn << 5) | (uint32_t)rt;
        return 0;
    }

    /* Exclusive & Ordered: LDXR/LDAXR/STXR/STLXR/LDAR/STLR */
    if (strncmp(mn, "ldxr", 4) == 0 || strncmp(mn, "ldaxr", 5) == 0 ||
        strncmp(mn, "stxr", 4) == 0 || strncmp(mn, "stlxr", 5) == 0 ||
        strncmp(mn, "ldar", 4) == 0 || strncmp(mn, "stlr", 4) == 0) {
        int is_load = (mn[0] == 'l');
        int is_acqrel = (mn[2] == 'a' || mn[2] == 'l');
        int is_ord = (strstr(mn, "xr") == NULL);
        char last = mn[strlen(mn) - 1];
        int sf = 0;
        int rt = parse_gpr(ops[is_load ? 0 : (is_ord ? 0 : 1)], &sf, NULL);
        unsigned size = (last == 'b') ? 0u : (last == 'h') ? 1u : (sf ? 3u : 2u);
        int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
        unsigned opt = 0;
        mc_expr_t imm;
        if (parse_mem_bracket(ops[nops - 1], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0) {
            return mc_err(file, line, "invalid memory operand");
        }
        int rs = (!is_load && !is_ord) ? parse_gpr(ops[0], NULL, NULL) : 31;
        *insn_out = (size << 30) | 0x08000000u | ((uint32_t)is_ord << 23) | ((uint32_t)is_load << 22) |
                    ((uint32_t)rs << 16) | ((uint32_t)(is_ord ? 1 : is_acqrel) << 15) | (31u << 10) |
                    ((uint32_t)rn << 5) | (uint32_t)rt;
        return 0;
    }

    /* LSE Atomics: LDADD/LDCLR/LDEOR/LDSET/LDSMAX/LDSMIN/LDUMAX/LDUMIN/SWP/CAS/CASP + ST* aliases */
    static const struct { const char *pfx; int o3; unsigned opc; int is_st; } lse_ops[] = {
        {"ldadd", 0, 0, 0}, {"ldclr", 0, 1, 0}, {"ldeor", 0, 2, 0}, {"ldset", 0, 3, 0},
        {"ldsmax", 0, 4, 0}, {"ldsmin", 0, 5, 0}, {"ldumax", 0, 6, 0}, {"ldumin", 0, 7, 0},
        {"stadd", 0, 0, 1}, {"stclr", 0, 1, 1}, {"steor", 0, 2, 1}, {"stset", 0, 3, 1},
        {"stsmax", 0, 4, 1}, {"stsmin", 0, 5, 1}, {"stumax", 0, 6, 1}, {"stumin", 0, 7, 1},
        {"swp", 1, 0, 0},
    };
    for (size_t i = 0; i < sizeof(lse_ops) / sizeof(lse_ops[0]); i++) {
        size_t plen = strlen(lse_ops[i].pfx);
        if (strncmp(mn, lse_ops[i].pfx, plen) == 0) {
            unsigned ar = 0, sz = 3;
            if (parse_atomic_ar(mn, plen, &ar, &sz) == 0) {
                int sf = 0;
                int rs = parse_gpr(ops[0], &sf, NULL);
                int rt = lse_ops[i].is_st ? 31 : parse_gpr(ops[1], NULL, NULL);
                int mem_idx = lse_ops[i].is_st ? 1 : 2;
                int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
                unsigned opt = 0;
                mc_expr_t imm;
                if (rs < 0 || rt < 0 || parse_mem_bracket(ops[mem_idx], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0) {
                    return mc_err(file, line, "invalid atomic operand");
                }
                if (sz == 3 && !sf) sz = 2;
                *insn_out = (sz << 30) | 0x38200000u | (ar << 22) | ((uint32_t)rs << 16) |
                            ((uint32_t)lse_ops[i].o3 << 15) | (lse_ops[i].opc << 12) | ((uint32_t)rn << 5) | (uint32_t)rt;
                return 0;
            }
        }
    }
    if (strncmp(mn, "casp", 4) == 0) {
        unsigned ar = 0, sz = 3;
        if (parse_atomic_ar(mn, 4, &ar, &sz) == 0 && nops == 5) {
            int sf = 0;
            int rs = parse_gpr(ops[0], &sf, NULL);
            int rt = parse_gpr(ops[2], NULL, NULL);
            int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
            unsigned opt = 0;
            mc_expr_t imm;
            if (rs < 0 || rt < 0 || parse_mem_bracket(ops[4], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0) {
                return mc_err(file, line, "invalid casp operand");
            }
            *insn_out = ((uint32_t)sf << 30) | 0x08207C00u | ((ar >> 1) << 22) | ((uint32_t)rs << 16) |
                        ((ar & 1u) << 15) | ((uint32_t)rn << 5) | (uint32_t)rt;
            return 0;
        }
    }
    if (strncmp(mn, "cas", 3) == 0) {
        unsigned ar = 0, sz = 3;
        if (parse_atomic_ar(mn, 3, &ar, &sz) == 0) {
            int sf = 0;
            int rs = parse_gpr(ops[0], &sf, NULL);
            int rt = parse_gpr(ops[1], NULL, NULL);
            int rn = 0, rm = -1, rm_sf = 0, has_s = 0, has_imm = 0;
            unsigned opt = 0;
            mc_expr_t imm;
            if (rs < 0 || rt < 0 || parse_mem_bracket(ops[2], &rn, &rm, &rm_sf, &opt, &has_s, &imm, &has_imm) != 0) {
                return mc_err(file, line, "invalid cas operand");
            }
            if (sz == 3 && !sf) sz = 2;
            *insn_out = (sz << 30) | 0x08A07C00u | ((ar >> 1) << 22) | ((uint32_t)rs << 16) |
                        ((ar & 1u) << 15) | ((uint32_t)rn << 5) | (uint32_t)rt;
            return 0;
        }
    }

    return mc_err(file, line, "unrecognized or unsupported instruction");
}
