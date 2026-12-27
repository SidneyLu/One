// Data relocations: ABS64, ABS32, PREL32, PREL64, and differences that need no relocation.
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_readelf -r %t.o | FileCheck %s
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_readelf -r %t.o
    .data
here:
    .quad   ext
    .quad   ext + 8
    .quad   local_obj
    .word   ext
    .word   ext - .
    .quad   ext - .
    .quad   there - here
there:
    .word   0
local_obj:
    .quad   0
// CHECK: Relocation{{[[:space:]]+}}section{{[[:space:]]+}}'.rela.data'{{.*}}contains{{[[:space:]]+}}6{{[[:space:]]+}}entries:
// CHECK: 0000000000000000 {{[0-9a-f]+}} R_AARCH64_ABS64 {{[0-9a-f]+}} ext{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000008 {{[0-9a-f]+}} R_AARCH64_ABS64 {{[0-9a-f]+}} ext{{[[:space:]]+}}+{{[[:space:]]+}}8
// CHECK: 0000000000000010 {{[0-9a-f]+}} R_AARCH64_ABS64 {{[0-9a-f]+}} .data{{[[:space:]]+}}+{{[[:space:]]+}}34
// CHECK: 0000000000000018 {{[0-9a-f]+}} R_AARCH64_ABS32 {{[0-9a-f]+}} ext{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 000000000000001c {{[0-9a-f]+}} R_AARCH64_PREL32 {{[0-9a-f]+}} ext{{[[:space:]]+}}+{{[[:space:]]+}}0
// CHECK: 0000000000000020 {{[0-9a-f]+}} R_AARCH64_PREL64 {{[0-9a-f]+}} ext{{[[:space:]]+}}+{{[[:space:]]+}}0
