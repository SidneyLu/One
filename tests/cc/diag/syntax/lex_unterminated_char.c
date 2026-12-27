// A character constant must end on the same line.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int c = 'a;
// CHECK: {{.*}}lex_unterminated_char.c:5:9: {{(fatal )?}}error:
