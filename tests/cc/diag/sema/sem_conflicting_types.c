// Redeclarations agree on the type.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int);
long f(int);
// CHECK: {{.*}}sem_conflicting_types.c:6:6: {{(fatal )?}}error:
