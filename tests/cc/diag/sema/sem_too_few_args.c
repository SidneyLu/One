// A call passes every parameter.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int g(int a, int b);
int f(void) {
    return g(1);
}
// CHECK: {{.*}}sem_too_few_args.c:7:15: {{(fatal )?}}error:
