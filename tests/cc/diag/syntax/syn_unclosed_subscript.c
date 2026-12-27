// An array declarator needs its ].
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int a[3 = {1, 2, 3};
// CHECK: {{.*}}syn_unclosed_subscript.c:5:11: {{(fatal )?}}error:
