#ifndef ONE_MC_H
#define ONE_MC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MC_MOD_NONE = 0,
    MC_MOD_LO12,
    MC_MOD_ABS_G0,
    MC_MOD_ABS_G0_NC,
    MC_MOD_ABS_G1,
    MC_MOD_ABS_G1_NC,
    MC_MOD_ABS_G2,
    MC_MOD_ABS_G2_NC,
    MC_MOD_ABS_G3,
} mc_mod_t;

typedef struct {
    int is_const;
    int64_t val;      /* constant value OR addend if symbol != NULL */
    char sym[128];    /* symbol name, or empty if pure constant */
    mc_mod_t mod;
    int is_local_num; /* numeric label ref e.g. 1b/1f */
    int local_num;
    int local_fwd;
} mc_expr_t;

/* Relocation kinds emitted by the encoder. */
typedef struct {
    int needed;
    uint32_t r_type; /* R_AARCH64_* */
    mc_expr_t expr;
} mc_fixup_t;

typedef struct {
    int show_encoding;
    int filetype_obj;
    const char *input_path;
    const char *output_path;
} mc_opts_t;

/* Parse and encode a single A64 instruction line.
 * On success returns 0 and sets *insn_out (and *fixup_out if non-NULL).
 * On error prints `file:line:col: error: ...` to stderr and returns -1. */
int mc_encode_insn(const char *file, int line, const char *mnemonic, const char *operands,
                   uint32_t *insn_out, mc_fixup_t *fixup_out);

/* Encode a logical immediate mask into N:immr:imms (13 bits). Returns 0 on success, -1 if invalid. */
int mc_encode_bitmask_imm(uint64_t imm, int sf, unsigned *n_out, unsigned *immr_out, unsigned *imms_out);

/* Parse a standalone constant/symbol expression. */
int mc_parse_expr(const char *s, mc_expr_t *out);

/* Run full assembler pipeline. Returns 0 on success, 1 on error. */
int mc_assemble_file(const mc_opts_t *opts);

#ifdef __cplusplus
}
#endif

#endif /* ONE_MC_H */
