#ifndef ONE_CC_H
#define ONE_CC_H

#include <stddef.h>
#include <stdio.h>

typedef struct {
    const char *file;
    int line;
    int col;
} one_cc_loc_t;

typedef struct one_cc_ast one_cc_ast_t;

char *one_cc_preprocess(const char *path, const char *src, char *errbuf, size_t errlen);
int   one_cc_check_syntax(const char *path, const char *src, FILE *diag_fp);
int   one_cc_emit_ir(const char *path, const char *src, FILE *out_fp, FILE *diag_fp);

#endif
