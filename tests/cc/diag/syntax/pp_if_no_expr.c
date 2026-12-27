// #if needs an expression.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#if
int x;
#endif
// CHECK: {{.*}}pp_if_no_expr.c:5:4: {{(fatal )?}}error:
