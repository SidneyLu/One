#ifndef ONE_IR_H
#define ONE_IR_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    IR_TY_VOID = 0,
    IR_TY_INT,
    IR_TY_PTR,
    IR_TY_ARRAY,
    IR_TY_FLOAT,
    IR_TY_DOUBLE,
    IR_TY_VEC
} one_ir_ty_kind_t;

typedef struct one_ir_type {
    one_ir_ty_kind_t kind;
    unsigned bits;
    uint64_t array_len;
    struct one_ir_type *elem;
} one_ir_type_t;

typedef enum {
    IR_OP_INVALID = 0,
    IR_OP_ALLOCA,
    IR_OP_LOAD,
    IR_OP_STORE,
    IR_OP_GEP,
    IR_OP_ADD,
    IR_OP_SUB,
    IR_OP_MUL,
    IR_OP_SDIV,
    IR_OP_UDIV,
    IR_OP_SREM,
    IR_OP_UREM,
    IR_OP_AND,
    IR_OP_OR,
    IR_OP_XOR,
    IR_OP_SHL,
    IR_OP_LSHR,
    IR_OP_ASHR,
    IR_OP_ICMP,
    IR_OP_SELECT,
    IR_OP_ZEXT,
    IR_OP_SEXT,
    IR_OP_TRUNC,
    IR_OP_PTRTOINT,
    IR_OP_INTTOPTR,
    IR_OP_BITCAST,
    IR_OP_PHI,
    IR_OP_CALL,
    IR_OP_BR,
    IR_OP_BR_COND,
    IR_OP_SWITCH,
    IR_OP_RET,
    IR_OP_RET_VOID,
    IR_OP_UNREACHABLE
} one_ir_op_t;

typedef enum {
    IR_ICMP_EQ = 0,
    IR_ICMP_NE,
    IR_ICMP_UGT,
    IR_ICMP_UGE,
    IR_ICMP_ULT,
    IR_ICMP_ULE,
    IR_ICMP_SGT,
    IR_ICMP_SGE,
    IR_ICMP_SLT,
    IR_ICMP_SLE
} one_ir_icmp_t;

typedef struct {
    int kind; /* 0 = const int, 1 = reg/arg name, 2 = global name, 3 = undef/null */
    one_ir_type_t *ty;
    int64_t iconst;
    char name[64];
} one_ir_val_t;

typedef struct {
    one_ir_val_t val;
    char bb[64];
} one_ir_phi_in_t;

typedef struct {
    int64_t val;
    char bb[64];
} one_ir_sw_case_t;

typedef struct one_ir_inst {
    one_ir_op_t op;
    char res[64];
    one_ir_type_t *ty;
    one_ir_type_t *aux_ty;
    one_ir_icmp_t pred;
    one_ir_val_t ops[8];
    int nops;
    one_ir_phi_in_t *phi_in;
    int nphi;
    one_ir_sw_case_t *sw_cases;
    int nsw;
    char target_bb[64];
    char false_bb[64];
    char callee[64];
    int is_indirect_call;
    one_ir_val_t call_fn_val;
    struct one_ir_inst *next;
} one_ir_inst_t;

typedef struct one_ir_bb {
    char name[64];
    one_ir_inst_t *first;
    one_ir_inst_t *last;
    struct one_ir_bb *next;
} one_ir_bb_t;

typedef struct {
    one_ir_type_t *ty;
    char name[64];
} one_ir_param_t;

typedef struct one_ir_func {
    char name[64];
    one_ir_type_t *ret_ty;
    one_ir_param_t params[16];
    int nparams;
    int is_decl;
    int is_vararg;
    one_ir_bb_t *entry;
    one_ir_bb_t *last_bb;
    struct one_ir_func *next;
} one_ir_func_t;

typedef struct one_ir_global {
    char name[64];
    one_ir_type_t *ty;
    int is_const;
    uint8_t *data;
    size_t data_len;
    struct one_ir_global *next;
} one_ir_global_t;

typedef struct one_ir_mod {
    one_ir_global_t *globals;
    one_ir_func_t *funcs;
    one_ir_type_t *types;
} one_ir_mod_t;

one_ir_mod_t *one_ir_parse(const char *src, char *errbuf, size_t errlen);
void          one_ir_free(one_ir_mod_t *m);
void          one_ir_print(const one_ir_mod_t *m, FILE *fp);
int           one_ir_verify(const one_ir_mod_t *m, char *errbuf, size_t errlen);
int           one_ir_run_passes(one_ir_mod_t *m, const char *passes);
int           one_ir_analyze_vectorizable(const one_ir_mod_t *m);
int           one_ir_run(const one_ir_mod_t *m, int argc, char **argv);
uint64_t      one_ir_type_size(const one_ir_type_t *t);

#endif /* ONE_IR_H */
