// Only functions and function pointers can be called.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    return x();
}
// CHECK: {{.*}}sem_call_non_function.c:6:13: {{(fatal )?}}error:
