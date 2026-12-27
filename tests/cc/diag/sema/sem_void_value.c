// A void expression has no value.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

void g(void);
int f(void) {
    int x = g();
    return x;
}
// CHECK: {{.*}}sem_void_value.c:7:9: {{(fatal )?}}error:
