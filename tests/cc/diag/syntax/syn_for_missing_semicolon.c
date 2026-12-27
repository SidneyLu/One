// The for header has two semicolons.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(void) {
    int i;
    int s = 0;
    for (i = 0; i < 10) {
        s += i;
    }
    return s;
}
// CHECK: {{.*}}syn_for_missing_semicolon.c:8:23: {{(fatal )?}}error:
