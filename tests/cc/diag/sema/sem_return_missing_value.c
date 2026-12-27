// A non-void function returns a value.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(void) {
    return;
}
// CHECK: {{.*}}sem_return_missing_value.c:6:5: {{(fatal )?}}error:
