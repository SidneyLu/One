// else belongs to an if.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    else
        return 1;
    return 0;
}
// CHECK: {{.*}}syn_else_without_if.c:6:5: {{(fatal )?}}error:
