// Only known directive names may follow #.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#frobnicate
int x;
// CHECK: {{.*}}pp_bad_directive.c:5:2: {{(fatal )?}}error:
