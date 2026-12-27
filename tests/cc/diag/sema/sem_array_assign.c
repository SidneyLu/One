// Arrays cannot be assigned.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int a[2], b[2];
void f(void) {
    a = b;
}
// CHECK: {{.*}}sem_array_assign.c:7:7: {{(fatal )?}}error:
