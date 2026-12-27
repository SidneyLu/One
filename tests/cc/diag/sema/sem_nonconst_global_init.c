// Static initializers are constant expressions.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int g(void);
int x = g();
// CHECK: {{.*}}sem_nonconst_global_init.c:6:9: {{(fatal )?}}error:
