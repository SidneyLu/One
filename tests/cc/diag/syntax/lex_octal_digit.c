// 8 and 9 are not octal digits.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int x = 0129;
// CHECK: {{.*}}lex_octal_digit.c:5:12: {{(fatal )?}}error:
