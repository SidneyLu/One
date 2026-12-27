/* one-cc: C frontend driver (tc-07, tc-08). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_cc.h"

static char *read_all(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    size_t cap = 4096, len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) { fclose(fp); return NULL; }
    for (;;) {
        if (len + 1024 >= cap) {
            cap *= 2;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) { free(buf); fclose(fp); return NULL; }
            buf = nb;
        }
        size_t n = fread(buf + len, 1, 1024, fp);
        len += n;
        if (n < 1024) break;
    }
    buf[len] = '\0';
    fclose(fp);
    return buf;
}

int main(int argc, char **argv) {
    const char *in_path = NULL;
    const char *out_path = NULL;
    int mode_pp = 0, mode_syntax = 0, mode_emit_llvm = 0, mode_compile_only = 0, mode_asm = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0) {
            puts("one-cc version 0.1");
            return 0;
        } else if (strcmp(argv[i], "-E") == 0) mode_pp = 1;
        else if (strcmp(argv[i], "-P") == 0) { /* no line markers */ }
        else if (strcmp(argv[i], "-c") == 0) mode_compile_only = 1;
        else if (strcmp(argv[i], "-fsyntax-only") == 0) mode_syntax = 1;
        else if (strcmp(argv[i], "-S") == 0) mode_asm = 1;
        else if (strcmp(argv[i], "-emit-llvm") == 0) mode_emit_llvm = 1;
        else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) out_path = argv[++i];
        else if ((strcmp(argv[i], "-I") == 0 || strcmp(argv[i], "-D") == 0 ||
                  strcmp(argv[i], "-T") == 0 || strcmp(argv[i], "-L") == 0 ||
                  strcmp(argv[i], "-l") == 0 || strcmp(argv[i], "--target") == 0 ||
                  strcmp(argv[i], "--features") == 0) && i + 1 < argc) { i++; }
        else if (argv[i][0] == '-') { /* accept -O*, -std=*, -W*, -f*, -m* */ }
        else in_path = argv[i];
    }
    (void)mode_compile_only; (void)mode_asm;

    if (!in_path) {
        fputs("one-cc: error: no input file\n", stderr);
        return 1;
    }
    char *src = read_all(in_path);
    if (!src) {
        fprintf(stderr, "one-cc: error: cannot read '%s'\n", in_path);
        return 1;
    }

    int rc = 0;
    if (mode_pp) {
        char *pp = one_cc_preprocess(in_path, src, NULL, 0);
        if (!pp) { free(src); return 1; }
        FILE *ofp = out_path ? fopen(out_path, "wb") : stdout;
        if (ofp) { fputs(pp, ofp); if (out_path) fclose(ofp); }
        free(pp);
    } else if (mode_syntax) {
        rc = one_cc_check_syntax(in_path, src, stderr);
    } else if (mode_emit_llvm) {
        FILE *ofp = out_path ? fopen(out_path, "wb") : stdout;
        if (!ofp) { free(src); return 1; }
        rc = one_cc_emit_ir(in_path, src, ofp, stderr);
        if (out_path) fclose(ofp);
    } else {
        rc = one_cc_check_syntax(in_path, src, stderr);
    }

    free(src);
    return rc;
}
