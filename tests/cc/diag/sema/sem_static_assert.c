// _Static_assert fails when its condition is zero.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

_Static_assert(sizeof(int) == 8, "int is not 8 bytes");
// CHECK: {{.*}}sem_static_assert.c:5:16: {{(fatal )?}}error:
