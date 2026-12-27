// References to local symbols in another section become section symbol + addend.
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_readelf -r %t.o | FileCheck %s
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_readelf -r %t.o
    .text
    .globl  entry
entry:
    adrp    x0, counter
    ldr     w1, [x0, :lo12:counter]
    adrp    x2, message
    add     x2, x2, :lo12:message
    bl      helper
    b       entry
helper:
    ret

    .data
    .zero   24
counter:
    .word   0

    .section .rodata, "a"
    .zero   10
message:
    .asciz  "hi"
    .quad   helper
// CHECK: Relocation{{[[:space:]]+}}section{{[[:space:]]+}}'.rela.text'{{.*}}contains{{[[:space:]]+}}5{{[[:space:]]+}}entries:
// CHECK: 0000000000000000 {{[0-9a-f]+}} R_AARCH64_ADR_PREL_PG_HI21 {{[0-9a-f]+}} .data{{[[:space:]]+}}+{{[[:space:]]+}}18
// CHECK: 0000000000000004 {{[0-9a-f]+}} R_AARCH64_LDST32_ABS_LO12_NC {{[0-9a-f]+}} .data{{[[:space:]]+}}+{{[[:space:]]+}}18
// CHECK: 0000000000000008 {{[0-9a-f]+}} R_AARCH64_ADR_PREL_PG_HI21 {{[0-9a-f]+}} .rodata{{[[:space:]]+}}+{{[[:space:]]+}}a
// CHECK: 000000000000000c {{[0-9a-f]+}} R_AARCH64_ADD_ABS_LO12_NC {{[0-9a-f]+}} .rodata{{[[:space:]]+}}+{{[[:space:]]+}}a
// CHECK: 0000000000000014 {{[0-9a-f]+}} R_AARCH64_JUMP26 {{[0-9a-f]+}} entry{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: Relocation{{[[:space:]]+}}section{{[[:space:]]+}}'.rela.rodata'{{.*}}contains{{[[:space:]]+}}1{{[[:space:]]+}}entries:
// CHECK: 000000000000000d {{[0-9a-f]+}} R_AARCH64_ABS64 {{[0-9a-f]+}} .text{{[[:space:]]+}}+{{[[:space:]]+}}18
