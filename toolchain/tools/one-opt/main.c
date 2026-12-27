/* one-opt: LLVM IR verifier & optimization driver (tc-06, tc-10). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_ir.h"

static char *read_file_all(const char *path) {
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

int main(int argc, char **argv) {
    const char *in_path = NULL;
    const char *out_path = NULL;
    const char *passes = NULL;
    int disable_output = 0;
    int do_verify = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0) {
            puts("one-opt version 0.1");
            return 0;
        } else if (strcmp(argv[i], "-disable-output") == 0) {
            disable_output = 1;
        } else if (strncmp(argv[i], "-passes=", 8) == 0) {
            passes = argv[i] + 8;
            if (strstr(passes, "verify")) do_verify = 1;
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (strcmp(argv[i], "-S") == 0) {
            /* text IR output is default */
        } else {
            in_path = argv[i];
        }
    }

    if (!in_path) {
        fputs("one-opt: error: no input file\n", stderr);
        return 1;
    }
    char *src = read_file_all(in_path);
    if (!src) {
        fprintf(stderr, "one-opt: error: cannot read '%s'\n", in_path);
        return 1;
    }
    char err[256] = {0};
    one_ir_mod_t *m = one_ir_parse(src, err, sizeof(err));
    free(src);
    if (!m) {
        fprintf(stderr, "one-opt: error: %s\n", err[0] ? err : "parse failed");
        return 1;
    }
    if (do_verify && one_ir_verify(m, err, sizeof(err)) != 0) {
        fprintf(stderr, "one-opt: verify error: %s\n", err);
        one_ir_free(m);
        return 1;
    }
    if (passes) {
        one_ir_run_passes(m, passes);
    }
    if (!disable_output) {
        FILE *ofp = out_path ? fopen(out_path, "wb") : stdout;
        if (ofp) {
            one_ir_print(m, ofp);
            if (out_path) fclose(ofp);
        }
    }
    one_ir_free(m);
    return 0;
}
