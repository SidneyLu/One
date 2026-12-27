// Invalid operands must be rejected with an error on the right line.
// RUN: not %mc -triple=aarch64 -mattr=+v9a %s 2>&1 | FileCheck %s
// AUTOCHECK: not %ref_mc -triple=aarch64 -mattr=+v9a %s 2>&1 | grep error:
    add     x0, x1, #4096
    and     x0, x1, #0
    mov     x0, #0x123456789
    ldr     x0, [x1, #3]
    ldr     x0, [x1, #32768]
    lsl     w0, w1, #32
    ubfx    x0, x1, #60, #8
    movz    w0, #1, lsl #32
    b.ne    #2
    tbz     w0, #32, #8
    ldp     x0, x1, [x2, #4]
    add     x0, x1, w2, uxtw #5
    madd    x0, x1, x2
    foo     x0, x1
    add     x32, x0, x1
// CHECK: {{.*}}operands.s:5:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:6:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:8:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:9:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:10:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:11:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:12:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:13:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:14:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:15:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:16:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:17:{{[0-9]+}}: error:
// CHECK: {{.*}}operands.s:18:{{[0-9]+}}: error:
