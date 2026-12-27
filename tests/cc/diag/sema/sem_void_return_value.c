// A void function returns no value.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

void f(void) {
    return 1;
}
// CHECK: {{.*}}sem_void_return_value.c:6:5: {{(fatal )?}}error:
