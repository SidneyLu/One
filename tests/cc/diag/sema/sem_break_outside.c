// break is only valid in a loop or switch.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

void f(void) {
    break;
}
// CHECK: {{.*}}sem_break_outside.c:6:5: {{(fatal )?}}error:
