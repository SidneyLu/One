// A function body ends with }; without it the next function lands inside the first one.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(void) {
    return 1;

int g(void) {
    return 2;
}
// CHECK: {{.*}}syn_missing_brace.c:8:13: {{(fatal )?}}error:
