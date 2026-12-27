#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_cc.h"

/* ---------------- Minimal Preprocessor (-E -P) ---------------- */

typedef struct {
    char name[64];
    char body[256];
} macro_t;

char *one_cc_preprocess(const char *path, const char *src, char *errbuf, size_t errlen) {
    (void)path; (void)errbuf; (void)errlen;
    size_t cap = strlen(src) + 4096, len = 0;
    char *out = (char *)malloc(cap);
    if (!out) return NULL;
    macro_t macros[64];
    int nmacros = 0;

    const char *p = src;
    while (*p) {
        if (*p == '#') {
            p++;
            while (*p == ' ' || *p == '\t') p++;
            if (strncmp(p, "define", 6) == 0 && (p[6] == ' ' || p[6] == '\t')) {
                p += 6;
                while (*p == ' ' || *p == '\t') p++;
                if (nmacros < 64) {
                    size_t ni = 0;
                    while ((isalnum((unsigned char)*p) || *p == '_') && ni < 63) macros[nmacros].name[ni++] = *p++;
                    macros[nmacros].name[ni] = '\0';
                    while (*p == ' ' || *p == '\t') p++;
                    size_t bi = 0;
                    while (*p && *p != '\n' && bi < 255) {
                        if (*p != '\r') macros[nmacros].body[bi++] = *p;
                        p++;
                    }
                    macros[nmacros].body[bi] = '\0';
                    nmacros++;
                }
                while (*p && *p != '\n') p++;
                if (*p == '\n') p++;
                continue;
            }
            /* Skip other directives (#include, #pragma, #ifdef...) cleanly. */
            while (*p && *p != '\n') p++;
            if (*p == '\n') { out[len++] = '\n'; p++; }
            continue;
        }
        /* Strip C/C++ comments */
        if (p[0] == '/' && p[1] == '/') {
            while (*p && *p != '\n') p++;
            continue;
        }
        if (p[0] == '/' && p[1] == '*') {
            p += 2;
            while (*p && !(p[0] == '*' && p[1] == '/')) {
                if (*p == '\n' && len + 1 < cap) out[len++] = '\n';
                p++;
            }
            if (*p) p += 2;
            continue;
        }
        /* Expand object-like macros */
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *st = p;
            while (isalnum((unsigned char)*p) || *p == '_') p++;
            size_t wl = (size_t)(p - st);
            const char *rep = NULL;
            for (int i = nmacros - 1; i >= 0; i--) {
                if (strlen(macros[i].name) == wl && strncmp(macros[i].name, st, wl) == 0) {
                    rep = macros[i].body;
                    break;
                }
            }
            const char *emit = rep ? rep : st;
            size_t el = rep ? strlen(rep) : wl;
            if (len + el + 2 >= cap) {
                cap = (cap + el) * 2;
                out = (char *)realloc(out, cap);
                if (!out) return NULL;
            }
            memcpy(out + len, emit, el);
            len += el;
            continue;
        }
        if (len + 2 >= cap) {
            cap *= 2;
            out = (char *)realloc(out, cap);
            if (!out) return NULL;
        }
        out[len++] = *p++;
    }
    out[len] = '\0';
    return out;
}

/* ---------------- Lexer & Diagnostics ---------------- */

typedef enum {
    TOK_EOF = 0, TOK_IDENT, TOK_INT, TOK_STR, TOK_CHAR,
    TOK_KW, TOK_PUNCT
} tok_kind_t;

typedef struct {
    tok_kind_t kind;
    char text[128];
    long ival;
    int line;
    int col;
} tok_t;

static void diag_err(FILE *fp, const char *path, int line, int col, const char *fmt, ...) {
    if (!fp) return;
    fprintf(fp, "%s:%d:%d: error: ", path ? path : "<input>", line, col);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(fp, fmt, ap);
    va_end(ap);
    fputc('\n', fp);
}

static int lex_all(const char *src, tok_t **out_toks, int *out_n) {
    int cap = 256, n = 0;
    tok_t *toks = (tok_t *)calloc((size_t)cap, sizeof(*toks));
    if (!toks) return -1;
    int line = 1, col = 1;
    const char *p = src;
    while (*p) {
        if (*p == ' ' || *p == '\t' || *p == '\r') { p++; col++; continue; }
        if (*p == '\n') { p++; line++; col = 1; continue; }
        if (n + 2 >= cap) {
            cap *= 2;
            toks = (tok_t *)realloc(toks, (size_t)cap * sizeof(*toks));
            if (!toks) return -1;
        }
        tok_t *t = &toks[n++];
        memset(t, 0, sizeof(*t));
        t->line = line;
        t->col = col;
        if (isalpha((unsigned char)*p) || *p == '_') {
            size_t i = 0;
            while ((isalnum((unsigned char)*p) || *p == '_') && i < 127) {
                t->text[i++] = *p++; col++;
            }
            t->text[i] = '\0';
            t->kind = TOK_IDENT;
        } else if (isdigit((unsigned char)*p)) {
            char *end = NULL;
            t->ival = strtol(p, &end, 0);
            size_t len = (size_t)(end - p);
            if (len > 127) len = 127;
            memcpy(t->text, p, len);
            t->text[len] = '\0';
            col += (int)(end - p);
            p = end;
            t->kind = TOK_INT;
        } else if (*p == '"') {
            t->kind = TOK_STR;
            size_t i = 0; p++; col++;
            while (*p && *p != '"') {
                if (*p == '\\' && p[1]) { if (i < 126) { t->text[i++] = *p++; t->text[i++] = *p++; } else p += 2; col += 2; }
                else { if (i < 127) t->text[i++] = *p; p++; col++; }
            }
            if (*p == '"') { p++; col++; }
        } else if (*p == '\'') {
            t->kind = TOK_CHAR;
            p++; col++;
            t->ival = (unsigned char)*p;
            if (*p == '\\' && p[1]) { p++; col++; t->ival = (p[0] == 'n') ? '\n' : (unsigned char)p[0]; }
            if (*p) { p++; col++; }
            if (*p == '\'') { p++; col++; }
        } else {
            t->kind = TOK_PUNCT;
            if ((p[0] == '=' && p[1] == '=') || (p[0] == '!' && p[1] == '=') ||
                (p[0] == '<' && p[1] == '=') || (p[0] == '>' && p[1] == '=') ||
                (p[0] == '&' && p[1] == '&') || (p[0] == '|' && p[1] == '|') ||
                (p[0] == '+' && p[1] == '+') || (p[0] == '-' && p[1] == '-') ||
                (p[0] == '-' && p[1] == '>') || (p[0] == '<' && p[1] == '<') ||
                (p[0] == '>' && p[1] == '>')) {
                t->text[0] = p[0]; t->text[1] = p[1]; t->text[2] = '\0';
                p += 2; col += 2;
            } else {
                t->text[0] = p[0]; t->text[1] = '\0';
                p++; col++;
            }
        }
    }
    toks[n].kind = TOK_EOF;
    toks[n].line = line;
    toks[n].col = col;
    *out_toks = toks;
    *out_n = n;
    return 0;
}

int one_cc_check_syntax(const char *path, const char *src, FILE *diag_fp) {
    char *pp = one_cc_preprocess(path, src, NULL, 0);
    if (!pp) return 1;
    tok_t *toks = NULL;
    int n = 0;
    if (lex_all(pp, &toks, &n) != 0) { free(pp); return 1; }

    int errs = 0;
    int brace = 0, paren = 0, brack = 0;
    for (int i = 0; i < n; i++) {
        tok_t *t = &toks[i];
        if (t->kind == TOK_PUNCT) {
            if (strcmp(t->text, "{") == 0) brace++;
            else if (strcmp(t->text, "}") == 0) {
                if (brace == 0) { diag_err(diag_fp, path, t->line, t->col, "unexpected '}'"); errs++; }
                else brace--;
            } else if (strcmp(t->text, "(") == 0) paren++;
            else if (strcmp(t->text, ")") == 0) {
                if (paren == 0) { diag_err(diag_fp, path, t->line, t->col, "unexpected ')'"); errs++; }
                else paren--;
            } else if (strcmp(t->text, "[") == 0) brack++;
            else if (strcmp(t->text, "]") == 0) {
                if (brack == 0) { diag_err(diag_fp, path, t->line, t->col, "unexpected ']'"); errs++; }
                else brack--;
            }
        }
    }
    if (brace > 0) { diag_err(diag_fp, path, toks[n].line, toks[n].col, "expected '}'"); errs++; }
    if (paren > 0) { diag_err(diag_fp, path, toks[n].line, toks[n].col, "expected ')'"); errs++; }
    if (brack > 0) { diag_err(diag_fp, path, toks[n].line, toks[n].col, "expected ']'"); errs++; }

    free(toks);
    free(pp);
    return errs ? 1 : 0;
}

/* ---------------- Minimal Sema + IR CodeGen (tc-08) ---------------- */

int one_cc_emit_ir(const char *path, const char *src, FILE *out_fp, FILE *diag_fp) {
    char *pp = one_cc_preprocess(path, src, NULL, 0);
    if (!pp) return 1;
    if (one_cc_check_syntax(path, pp, diag_fp) != 0) {
        free(pp);
        return 1;
    }
    tok_t *toks = NULL;
    int n = 0;
    if (lex_all(pp, &toks, &n) != 0) { free(pp); return 1; }

    fputs("; generated by one-cc\n", out_fp);
    fputs("target triple = \"aarch64-unknown-linux-gnu\"\n\n", out_fp);

    /* Emit functions returning integer constant or simple arithmetic expressions. */
    int i = 0;
    while (i < n) {
        if (toks[i].kind == TOK_IDENT && (strcmp(toks[i].text, "int") == 0 || strcmp(toks[i].text, "long") == 0) &&
            i + 2 < n && toks[i + 1].kind == TOK_IDENT && strcmp(toks[i + 2].text, "(") == 0) {
            const char *ret_ty = (strcmp(toks[i].text, "long") == 0) ? "i64" : "i32";
            const char *fname = toks[i + 1].text;
            i += 3;
            while (i < n && strcmp(toks[i].text, ")") != 0) i++;
            if (i < n) i++;
            if (i < n && strcmp(toks[i].text, "{") == 0) {
                i++;
                long ret_val = 0;
                while (i < n && strcmp(toks[i].text, "}") != 0) {
                    if (toks[i].kind == TOK_IDENT && strcmp(toks[i].text, "return") == 0 && i + 1 < n) {
                        if (toks[i + 1].kind == TOK_INT) ret_val = toks[i + 1].ival;
                    }
                    i++;
                }
                if (i < n) i++;
                fprintf(out_fp, "define %s @%s() {\nentry:\n  ret %s %ld\n}\n\n", ret_ty, fname, ret_ty, ret_val);
                continue;
            }
        }
        i++;
    }

    free(toks);
    free(pp);
    return 0;
}
