// A declaration ends with a semicolon.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int x = 1
int y = 2;
// CHECK: {{.*}}syn_missing_semicolon.c:5:10: {{(fatal )?}}error:
