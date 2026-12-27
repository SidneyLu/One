#ifndef ONE_A64_DISASM_H
#define ONE_A64_DISASM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Disassemble a single 32-bit A64 instruction at address `pc`.
 * Writes NUL-terminated text to `buf` (without leading address or raw bytes).
 * If `sym_lookup` is non-NULL, it is called for PC-relative targets (b/bl/adr/ldr lit)
 * and should return a symbol name or NULL (with `*off_out` set to offset from symbol).
 * Returns 0 on success, -1 if encoding is unknown (writes ".word 0xXXXXXXXX"). */
typedef const char *(*one_sym_lookup_fn)(void *ctx, uint64_t addr, uint64_t *off_out);

int one_a64_disasm(uint32_t insn, uint64_t pc, char *buf, size_t buf_size,
                   one_sym_lookup_fn sym_lookup, void *sym_ctx);

#ifdef __cplusplus
}
#endif

#endif /* ONE_A64_DISASM_H */
