// A function has one definition.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(void) {
    return 1;
}
int f(void) {
    return 2;
}
// CHECK: {{.*}}sem_function_redefinition.c:8:5: {{(fatal )?}}error:
