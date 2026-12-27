// Arithmetic needs arithmetic operands.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

struct p {
    int x;
};
int f(struct p a, struct p b) {
    return a + b;
}
// CHECK: {{.*}}sem_invalid_operands.c:9:14: {{(fatal )?}}error:
