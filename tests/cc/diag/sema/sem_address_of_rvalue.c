// & needs an lvalue.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int *f(void) {
    return &(1 + 2);
}
// CHECK: {{.*}}sem_address_of_rvalue.c:6:12: {{(fatal )?}}error:
