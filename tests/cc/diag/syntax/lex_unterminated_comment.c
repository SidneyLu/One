// A block comment must be closed before the end of the file.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int main(void) {
    return 0;
}
/* this comment never ends
// CHECK: {{.*}}lex_unterminated_comment.c:8:1: {{(fatal )?}}error:
