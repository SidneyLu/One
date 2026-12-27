// Symbol directives: binding, type, size, .set; .L labels stay out of the symbol table.
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_readelf -s %t.o | FileCheck %s
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_readelf -s %t.o
    .text
    .globl  gfunc
    .type   gfunc, @function
gfunc:
    nop
    b       .Linternal
.Linternal:
    ret
    .size   gfunc, . - gfunc

    .local  lfunc
    .type   lfunc, @function
lfunc:
    ret
    .size   lfunc, 4

    .weak   wsym
wsym:
    ret

    .data
    .globl  gobj
    .type   gobj, @object
    .balign 8
gobj:
    .quad   0
    .size   gobj, 8

    .globl  ABSCONST
    .set    ABSCONST, 0x1234
    .equ    LOCALCONST, 42
    .word   LOCALCONST
    .quad   undefined_sym
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}0000000000000000{{[[:space:]]+}}0{{[[:space:]]+}}NOTYPE{{[[:space:]]+}}LOCAL{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}$x
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}000000000000000c{{[[:space:]]+}}4{{[[:space:]]+}}FUNC{{[[:space:]]+}}LOCAL{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}lfunc
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}0000000000000000{{[[:space:]]+}}0{{[[:space:]]+}}NOTYPE{{[[:space:]]+}}LOCAL{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}$d
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}000000000000002a{{[[:space:]]+}}0{{[[:space:]]+}}NOTYPE{{[[:space:]]+}}LOCAL{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}ABS{{[[:space:]]+}}LOCALCONST
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}0000000000000000{{[[:space:]]+}}12{{[[:space:]]+}}FUNC{{[[:space:]]+}}GLOBAL{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}gfunc
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}0000000000000010{{[[:space:]]+}}0{{[[:space:]]+}}NOTYPE{{[[:space:]]+}}WEAK{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}wsym
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}0000000000000000{{[[:space:]]+}}8{{[[:space:]]+}}OBJECT{{[[:space:]]+}}GLOBAL{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}gobj
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}0000000000001234{{[[:space:]]+}}0{{[[:space:]]+}}NOTYPE{{[[:space:]]+}}GLOBAL{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}ABS{{[[:space:]]+}}ABSCONST
// CHECK-DAG: {{[0-9]+}}:{{[[:space:]]+}}0000000000000000{{[[:space:]]+}}0{{[[:space:]]+}}NOTYPE{{[[:space:]]+}}GLOBAL{{[[:space:]]+}}DEFAULT{{[[:space:]]+}}UND{{[[:space:]]+}}undefined_sym
