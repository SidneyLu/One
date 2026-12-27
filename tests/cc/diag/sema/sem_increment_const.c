// A const object cannot be incremented.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

const int c = 0;
void f(void) {
    c++;
}
// CHECK: {{.*}}sem_increment_const.c:7:6: {{(fatal )?}}error:
