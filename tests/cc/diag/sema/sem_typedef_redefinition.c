// A typedef may only be repeated with the same type.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

typedef int T;
typedef long T;
// CHECK: {{.*}}sem_typedef_redefinition.c:6:14: {{(fatal )?}}error:
