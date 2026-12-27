// do needs a while.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    do {
        x--;
    } (x > 0);
    return x;
}
// CHECK: {{.*}}syn_missing_while.c:8:7: {{(fatal )?}}error:
