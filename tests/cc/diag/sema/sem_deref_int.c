// * needs a pointer operand.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    return *x;
}
// CHECK: {{.*}}sem_deref_int.c:6:12: {{(fatal )?}}error:
