// goto needs a label in the same function.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

void f(void) {
    goto nowhere;
}
// CHECK: {{.*}}sem_undeclared_label.c:6:10: {{(fatal )?}}error:
