// A name is defined once per scope.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(void) {
    int x = 1;
    int x = 2;
    return x;
}
// CHECK: {{.*}}sem_redefinition.c:7:9: {{(fatal )?}}error:
