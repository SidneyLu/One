/* one-lli: LLVM IR interpreter (tc-06). */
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
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0) {
            puts("one-lli version 0.1");
            return 0;
        } else if (strcmp(argv[i], "-force-interpreter") == 0) {
            /* always interpreted */
        } else {
            in_path = argv[i];
            break;
        }
    }
    if (!in_path) {
        fputs("one-lli: error: no input file\n", stderr);
        return 1;
    }
    char *src = read_file_all(in_path);
    if (!src) {
        fprintf(stderr, "one-lli: error: cannot read '%s'\n", in_path);
        return 1;
    }
    char err[256] = {0};
    one_ir_mod_t *m = one_ir_parse(src, err, sizeof(err));
    free(src);
    if (!m) {
        fprintf(stderr, "one-lli: error: %s\n", err[0] ? err : "parse failed");
        return 1;
    }
    int rc = one_ir_run(m, argc, argv);
    one_ir_free(m);
    return rc;
}
