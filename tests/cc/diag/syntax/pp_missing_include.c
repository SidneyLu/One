// An included file must exist.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#include "does_not_exist.h"
int x;
// CHECK: {{.*}}pp_missing_include.c:5:10: {{(fatal )?}}error:
