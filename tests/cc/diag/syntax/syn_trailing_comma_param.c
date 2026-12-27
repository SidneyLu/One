// A parameter list has no trailing comma.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int a, ) {
    return a;
}
// CHECK: {{.*}}syn_trailing_comma_param.c:5:14: {{(fatal )?}}error:
