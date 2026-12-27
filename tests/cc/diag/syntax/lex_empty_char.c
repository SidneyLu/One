// A character constant holds at least one character.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int c = '';
// CHECK: {{.*}}lex_empty_char.c:5:9: {{(fatal )?}}error:
