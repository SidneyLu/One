// An enumeration constant is an ordinary identifier.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

enum { A };
int A;
// CHECK: {{.*}}sem_enum_redeclared.c:6:5: {{(fatal )?}}error:
