#ifndef ONE_TBLGEN_H
#define ONE_TBLGEN_H

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct tg_ctx tg_ctx_t;

tg_ctx_t *tg_create(void);
void tg_destroy(tg_ctx_t *ctx);
void tg_add_include_dir(tg_ctx_t *ctx, const char *dir);
int tg_parse_file(tg_ctx_t *ctx, const char *path);
void tg_print_records(const tg_ctx_t *ctx, FILE *out);

#ifdef __cplusplus
}
#endif

#endif /* ONE_TBLGEN_H */
