// #endif closes an open conditional.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int x;
#endif
// CHECK: {{.*}}pp_endif_without_if.c:6:2: {{(fatal )?}}error:
