// A function-like macro takes as many arguments as it has parameters.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#define ADD(a, b) ((a) + (b))
int x = ADD(1);
// CHECK: {{.*}}pp_macro_too_few_args.c:6:14: {{(fatal )?}}error:
