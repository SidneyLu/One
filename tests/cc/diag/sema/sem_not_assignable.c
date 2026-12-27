// The left side of = must be a modifiable lvalue.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    3 = x;
    return x;
}
// CHECK: {{.*}}sem_not_assignable.c:6:7: {{(fatal )?}}error:
