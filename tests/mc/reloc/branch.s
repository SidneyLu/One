// Branches to undefined symbols: JUMP26, CALL26, CONDBR19, TSTBR14.
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_readelf -r %t.o | FileCheck %s
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_readelf -r %t.o
    .text
    b       ext_func
    bl      ext_func
    bl      other_func
    b.ne    ext_label
    cbz     x0, ext_label
    cbnz    w1, ext_label
    tbz     w2, #3, ext_label
    tbnz    x3, #40, ext_label
    b       ext_func + 8
// CHECK: Relocation{{[[:space:]]+}}section{{[[:space:]]+}}'.rela.text'{{.*}}contains{{[[:space:]]+}}9{{[[:space:]]+}}entries:
// CHECK: 0000000000000000 {{[0-9a-f]+}} R_AARCH64_JUMP26 {{[0-9a-f]+}} ext_func{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000004 {{[0-9a-f]+}} R_AARCH64_CALL26 {{[0-9a-f]+}} ext_func{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000008 {{[0-9a-f]+}} R_AARCH64_CALL26 {{[0-9a-f]+}} other_func{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 000000000000000c {{[0-9a-f]+}} R_AARCH64_CONDBR19 {{[0-9a-f]+}} ext_label{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000010 {{[0-9a-f]+}} R_AARCH64_CONDBR19 {{[0-9a-f]+}} ext_label{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000014 {{[0-9a-f]+}} R_AARCH64_CONDBR19 {{[0-9a-f]+}} ext_label{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000018 {{[0-9a-f]+}} R_AARCH64_TSTBR14 {{[0-9a-f]+}} ext_label{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 000000000000001c {{[0-9a-f]+}} R_AARCH64_TSTBR14 {{[0-9a-f]+}} ext_label{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000020 {{[0-9a-f]+}} R_AARCH64_JUMP26 {{[0-9a-f]+}} ext_func{{[[:space:]]+}}+{{[[:space:]]+}}8
