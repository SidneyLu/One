// Page-relative addressing: ADR_PREL_PG_HI21, ADD_ABS_LO12_NC, LDST{8,16,32,64,128}_ABS_LO12_NC,
// plus ADR_PREL_LO21 and LD_PREL_LO19.
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_readelf -r %t.o | FileCheck %s
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_readelf -r %t.o
    .text
    adrp    x0, var
    add     x0, x0, :lo12:var
    ldr     x1, [x0, :lo12:var]
    ldr     w2, [x0, :lo12:var]
    ldrh    w3, [x0, :lo12:var]
    ldrb    w4, [x0, :lo12:var]
    ldr     q5, [x0, :lo12:var]
    str     x6, [x0, :lo12:var+16]
    adrp    x7, var + 4096
    adr     x8, var
    ldr     x9, var
    ldr     w10, var + 8
// CHECK: Relocation{{[[:space:]]+}}section{{[[:space:]]+}}'.rela.text'{{.*}}contains{{[[:space:]]+}}12{{[[:space:]]+}}entries:
// CHECK: 0000000000000000 {{[0-9a-f]+}} R_AARCH64_ADR_PREL_PG_HI21 {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000004 {{[0-9a-f]+}} R_AARCH64_ADD_ABS_LO12_NC {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000008 {{[0-9a-f]+}} R_AARCH64_LDST64_ABS_LO12_NC {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 000000000000000c {{[0-9a-f]+}} R_AARCH64_LDST32_ABS_LO12_NC {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000010 {{[0-9a-f]+}} R_AARCH64_LDST16_ABS_LO12_NC {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000014 {{[0-9a-f]+}} R_AARCH64_LDST8_ABS_LO12_NC {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000018 {{[0-9a-f]+}} R_AARCH64_LDST128_ABS_LO12_NC {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 000000000000001c {{[0-9a-f]+}} R_AARCH64_LDST64_ABS_LO12_NC {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}10
// CHECK: 0000000000000020 {{[0-9a-f]+}} R_AARCH64_ADR_PREL_PG_HI21 {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}1000
// CHECK: 0000000000000024 {{[0-9a-f]+}} R_AARCH64_ADR_PREL_LO21 {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000028 {{[0-9a-f]+}} R_AARCH64_LD_PREL_LO19 {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 000000000000002c {{[0-9a-f]+}} R_AARCH64_LD_PREL_LO19 {{[0-9a-f]+}} var{{[[:space:]]+}}+{{[[:space:]]+}}8
