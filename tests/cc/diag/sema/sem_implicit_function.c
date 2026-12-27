// C99 removed implicit function declarations.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(void) {
    return undeclared_fn(1);
}
// CHECK: {{.*}}sem_implicit_function.c:6:12: {{(fatal )?}}error:
