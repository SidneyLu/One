// ?: needs both branches.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int a) {
    return a ? 1;
}
// CHECK: {{.*}}syn_ternary_missing_colon.c:6:17: {{(fatal )?}}error:
