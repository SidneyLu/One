// Section directives: types, flags, sizes and alignment.
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_readelf -S %t.o | FileCheck %s
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_readelf -S %t.o
    .text
    nop
    .balign 16
    ret

    .data
    .quad   1, 2, 3

    .bss
    .balign 32
    .zero   100

    .section .rodata.cst, "a", @progbits
    .word   1

    .section .mydata, "aw", @progbits
    .balign 64
    .byte   1

    .section .mybss, "aw", @nobits
    .zero   4096

    .section .text.hot, "ax", @progbits
    .balign 8
    mov     x0, #1
    ret
// CHECK-DAG: {{\[ *[0-9]+\]}}{{[[:space:]]+}}.text{{[[:space:]]+}}PROGBITS{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}000014{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}AX{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}16
// CHECK-DAG: {{\[ *[0-9]+\]}}{{[[:space:]]+}}.data{{[[:space:]]+}}PROGBITS{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}000018{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}WA{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}1
// CHECK-DAG: {{\[ *[0-9]+\]}}{{[[:space:]]+}}.bss{{[[:space:]]+}}NOBITS{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}000064{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}WA{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}32
// CHECK-DAG: {{\[ *[0-9]+\]}}{{[[:space:]]+}}.rodata.cst{{[[:space:]]+}}PROGBITS{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}000004{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}A{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}1
// CHECK-DAG: {{\[ *[0-9]+\]}}{{[[:space:]]+}}.mydata{{[[:space:]]+}}PROGBITS{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}000001{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}WA{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}64
// CHECK-DAG: {{\[ *[0-9]+\]}}{{[[:space:]]+}}.mybss{{[[:space:]]+}}NOBITS{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}001000{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}WA{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}1
// CHECK-DAG: {{\[ *[0-9]+\]}}{{[[:space:]]+}}.text.hot{{[[:space:]]+}}PROGBITS{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}000008{{[[:space:]]+}}{{[0-9a-f]+}}{{[[:space:]]+}}AX{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}{{[0-9]+}}{{[[:space:]]+}}8
