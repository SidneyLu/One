// Parentheses must balance.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    if ((x > 1) {
        return 1;
    }
    return 0;
}
// CHECK: {{.*}}syn_missing_paren.c:6:17: {{(fatal )?}}error:
