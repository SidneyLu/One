// A string literal must end on the same line.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

const char *s = "never closed;
int main(void) {
    return 0;
}
// CHECK: {{.*}}lex_unterminated_string.c:5:17: {{(fatal )?}}error:
