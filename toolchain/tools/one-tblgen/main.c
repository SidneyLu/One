#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_tblgen.h"

int main(int argc, char **argv) {
    int print_records = 0;
    const char *input = NULL;
    const char *output = NULL;
    tg_ctx_t *ctx = tg_create();

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--version") == 0) {
            puts("one-tblgen version 0.1.0");
            tg_destroy(ctx);
            return 0;
        } else if (strcmp(arg, "--print-records") == 0 || strcmp(arg, "-print-records") == 0) {
            print_records = 1;
        } else if (strcmp(arg, "-I") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-tblgen: error: missing directory after -I\n");
                tg_destroy(ctx);
                return 1;
            }
            tg_add_include_dir(ctx, argv[i]);
        } else if (strncmp(arg, "-I", 2) == 0 && arg[2] != '\0') {
            tg_add_include_dir(ctx, arg + 2);
        } else if (strcmp(arg, "-o") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-tblgen: error: missing file after -o\n");
                tg_destroy(ctx);
                return 1;
            }
            output = argv[i];
        } else if (!input) {
            input = arg;
        } else {
            fprintf(stderr, "one-tblgen: error: unexpected argument '%s'\n", arg);
            tg_destroy(ctx);
            return 1;
        }
    }

    if (!input) {
        fprintf(stderr, "usage: one-tblgen --print-records [-I dir] <input.td> [-o output]\n");
        tg_destroy(ctx);
        return 1;
    }

    if (tg_parse_file(ctx, input) != 0) {
        fprintf(stderr, "one-tblgen: error: failed to parse '%s'\n", input);
        tg_destroy(ctx);
        return 1;
    }

    FILE *out = stdout;
    int close_out = 0;
    if (output && strcmp(output, "-") != 0) {
        out = fopen(output, "w");
        if (!out) {
            fprintf(stderr, "one-tblgen: error: cannot open output '%s'\n", output);
            tg_destroy(ctx);
            return 1;
        }
        close_out = 1;
    }

    if (print_records || !output) {
        tg_print_records(ctx, out);
    }

    if (close_out) fclose(out);
    tg_destroy(ctx);
    return 0;
}
