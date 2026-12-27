// sizeof needs a complete type.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

struct s;
int n = sizeof(struct s);
// CHECK: {{.*}}sem_sizeof_incomplete.c:6:9: {{(fatal )?}}error:
