// A const object cannot be assigned.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(void) {
    const int x = 1;
    x = 2;
    return x;
}
// CHECK: {{.*}}sem_assign_const.c:7:7: {{(fatal )?}}error:
