// An operator needs an operand.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int x = 1 + * ;
// CHECK: {{.*}}syn_bad_expression.c:5:15: {{(fatal )?}}error:
