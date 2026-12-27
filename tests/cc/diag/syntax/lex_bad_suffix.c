// Integer suffixes are combinations of U, L and LL.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int x = 12abc;
// CHECK: {{.*}}lex_bad_suffix.c:5:11: {{(fatal )?}}error:
