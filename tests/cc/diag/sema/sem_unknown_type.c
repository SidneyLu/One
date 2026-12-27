// Type names must be declared.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

foo_t x;
// CHECK: {{.*}}sem_unknown_type.c:5:1: {{(fatal )?}}error:
