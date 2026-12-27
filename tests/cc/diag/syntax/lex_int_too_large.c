// An integer constant must fit in some integer type.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

unsigned long x = 99999999999999999999;
// CHECK: {{.*}}lex_int_too_large.c:5:19: {{(fatal )?}}error:
