// #define needs a macro name.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#define
int x;
// CHECK: {{.*}}pp_define_no_name.c:5:8: {{(fatal )?}}error:
