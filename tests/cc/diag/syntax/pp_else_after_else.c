// A conditional group has at most one #else.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#if 0
int a;
#else
int b;
#else
int c;
#endif
// CHECK: {{.*}}pp_else_after_else.c:9:2: {{(fatal )?}}error:
