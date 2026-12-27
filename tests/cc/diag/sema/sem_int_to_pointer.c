// Integers do not convert implicitly to pointers.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int *p = 5;
// CHECK: {{.*}}sem_int_to_pointer.c:5:6: {{(fatal )?}}error:
