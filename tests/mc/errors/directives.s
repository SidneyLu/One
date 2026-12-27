// Malformed directives and expressions.
// RUN: not %mc -triple=aarch64 %s 2>&1 | FileCheck %s
// AUTOCHECK: not %ref_mc -triple=aarch64 %s 2>&1 | grep error:
    .byte   256 * 256 * 256 * 256 * 256
    .p2align 99
    .section
    .word   1 +
    .ascii  "unterminated
    .quad   (1
label:
label:
// CHECK: {{.*}}directives.s:4:{{[0-9]+}}: error:
// CHECK: {{.*}}directives.s:5:{{[0-9]+}}: error:
// CHECK: {{.*}}directives.s:6:{{[0-9]+}}: error:
// CHECK: {{.*}}directives.s:7:{{[0-9]+}}: error:
// CHECK: {{.*}}directives.s:8:{{[0-9]+}}: error:
