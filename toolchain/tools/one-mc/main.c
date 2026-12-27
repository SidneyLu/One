#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_mc.h"

int main(int argc, char **argv) {
    mc_opts_t opts;
    memset(&opts, 0, sizeof(opts));

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--version") == 0) {
            puts("one-mc version 0.1.0");
            return 0;
        } else if (strcmp(arg, "-show-encoding") == 0 || strcmp(arg, "--show-encoding") == 0) {
            opts.show_encoding = 1;
        } else if (strcmp(arg, "-filetype=obj") == 0 || strcmp(arg, "--filetype=obj") == 0) {
            opts.filetype_obj = 1;
        } else if (strcmp(arg, "-filetype=asm") == 0 || strcmp(arg, "--filetype=asm") == 0) {
            opts.filetype_obj = 0;
        } else if (strncmp(arg, "-triple=", 8) == 0 || strncmp(arg, "--triple=", 9) == 0 ||
                   strncmp(arg, "-mattr=", 7) == 0 || strncmp(arg, "--mattr=", 8) == 0) {
            /* Accepted. */
        } else if (strcmp(arg, "-o") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-mc: error: missing output path after -o\n");
                return 1;
            }
            opts.output_path = argv[i];
        } else if (arg[0] == '-' && arg[1] != '\0') {
            fprintf(stderr, "one-mc: error: unknown option '%s'\n", arg);
            return 1;
        } else {
            opts.input_path = arg;
        }
    }

    return mc_assemble_file(&opts);
}
