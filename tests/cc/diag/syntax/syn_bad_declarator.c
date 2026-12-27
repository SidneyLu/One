// A declarator in parentheses must be closed.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int (x;
// CHECK: {{.*}}syn_bad_declarator.c:5:7: {{(fatal )?}}error:
