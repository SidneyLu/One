// C99 removed implicit int.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

f(void) {
    return 0;
}
// CHECK: {{.*}}sem_implicit_int.c:5:1: {{(fatal )?}}error:
