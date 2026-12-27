// Array sizes are positive.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int a[-1];
// CHECK: {{.*}}sem_negative_array.c:5:7: {{(fatal )?}}error:
