// Identifiers must be declared before use.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(void) {
    return y;
}
// CHECK: {{.*}}sem_undeclared.c:6:12: {{(fatal )?}}error:
