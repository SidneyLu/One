// Absolute addresses built with movz/movk: MOVW_UABS_G0..G3 (with and without _NC).
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_readelf -r %t.o | FileCheck %s
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_readelf -r %t.o
    .text
    movz    x0, #:abs_g3:sym
    movk    x0, #:abs_g2_nc:sym
    movk    x0, #:abs_g1_nc:sym
    movk    x0, #:abs_g0_nc:sym
    movz    x1, #:abs_g0:small
    movz    x2, #:abs_g1:mid
    movz    x3, #:abs_g2:big
// CHECK: Relocation{{[[:space:]]+}}section{{[[:space:]]+}}'.rela.text'{{.*}}contains{{[[:space:]]+}}7{{[[:space:]]+}}entries:
// CHECK: 0000000000000000 {{[0-9a-f]+}} R_AARCH64_MOVW_UABS_G3 {{[0-9a-f]+}} sym{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000004 {{[0-9a-f]+}} R_AARCH64_MOVW_UABS_G2_NC {{[0-9a-f]+}} sym{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000008 {{[0-9a-f]+}} R_AARCH64_MOVW_UABS_G1_NC {{[0-9a-f]+}} sym{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 000000000000000c {{[0-9a-f]+}} R_AARCH64_MOVW_UABS_G0_NC {{[0-9a-f]+}} sym{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000010 {{[0-9a-f]+}} R_AARCH64_MOVW_UABS_G0 {{[0-9a-f]+}} small{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000014 {{[0-9a-f]+}} R_AARCH64_MOVW_UABS_G1 {{[0-9a-f]+}} mid{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000018 {{[0-9a-f]+}} R_AARCH64_MOVW_UABS_G2 {{[0-9a-f]+}} big{{[[:space:]]+}}+{{[[:space:]]+}}0
