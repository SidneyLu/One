// [] needs an array or pointer.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    return x[1];
}
// CHECK: {{.*}}sem_subscript_non_array.c:6:13: {{(fatal )?}}error:
