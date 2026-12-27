// ## must form a single valid token.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#define PASTE(a, b) a##b
int x = 1 PASTE(+, -) 2;
// CHECK: {{.*}}pp_paste_invalid.c:6:11: {{(fatal )?}}error:
