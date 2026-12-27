/* X-macros: one list (Inputs/ops.def) expanded several ways through #include and #define/#undef. */
#include "rt.h"

enum opcode {
#define OP(name, code, text) OP_##name = code,
#include "Inputs/ops.def"
#undef OP
    OP_COUNT
};

static const char *const op_text[] = {
#define OP(name, code, text) [code] = text,
#include "Inputs/ops.def"
#undef OP
};

static const char *const op_ident[] = {
#define OP(name, code, text) [code] = #name,
#include "Inputs/ops.def"
#undef OP
};

static int mnemonic_length(enum opcode op) {
    switch (op) {
#define OP(name, code, text)                                                                       \
    case OP_##name:                                                                                \
        return sizeof(text) - 1;
#include "Inputs/ops.def"
#undef OP
    default:
        return -1;
    }
}

int main(void) {
    int i;
    for (i = 0; i < OP_COUNT; i++)
        printf("%d %s %s %d\n", i, op_ident[i] ? op_ident[i] : "-", op_text[i] ? op_text[i] : "-",
               mnemonic_length((enum opcode)i));
    printf("count %d sub %d tables %d\n", OP_COUNT, OP_SUB, (int)(sizeof op_text / sizeof op_text[0]));
    return 0;
}
