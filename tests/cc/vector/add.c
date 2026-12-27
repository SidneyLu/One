// RUN: %xcc -S -O2 --features sve2 --target linux-nolibc %s -o - | FileCheck %s
// A counted, unit-stride, loop-carried-free loop. -O2 sve2 must predicate it with whilelo.
// CHECK-LABEL: add:
// CHECK: whilelo
// CHECK: ld1w
// CHECK: add z
// CHECK-LABEL: scale:
// CHECK: whilelo
// CHECK: fadd

void add(int *a, int *b, int *c, unsigned long n) {
    unsigned long i;
    for (i = 0; i < n; i++)
        c[i] = a[i] + b[i];
}

void scale(float *a, float *b, unsigned long n) {
    unsigned long i;
    for (i = 0; i < n; i++)
        b[i] = a[i] + b[i];
}
