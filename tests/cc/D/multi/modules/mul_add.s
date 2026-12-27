// Assembly half of the modules test: called from C, and calling back into C.
    .text
    .globl asm_mul_add
    .type asm_mul_add, @function
// long asm_mul_add(long a, long b, long c): a * b + c
asm_mul_add:
    madd x0, x0, x1, x2
    ret
    .size asm_mul_add, . - asm_mul_add

    .globl asm_call_back
    .type asm_call_back, @function
// long asm_call_back(long (*fn)(long), long arg): fn(arg) + 1
asm_call_back:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    mov x16, x0
    mov x0, x1
    blr x16
    add x0, x0, #1
    ldp x29, x30, [sp], #16
    ret
    .size asm_call_back, . - asm_call_back
