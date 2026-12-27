// Objects need a complete type.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

struct s;
void f(void) {
    struct s v;
}
// CHECK: {{.*}}sem_incomplete_type.c:7:14: {{(fatal )?}}error:
