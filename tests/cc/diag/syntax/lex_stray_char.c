// A character that starts no token.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int main(void) {
    int x = 1 @ 2;
    return x;
}
// CHECK: {{.*}}lex_stray_char.c:6:14: {{(fatal )?}}error:
