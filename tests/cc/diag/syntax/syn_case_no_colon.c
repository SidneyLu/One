// A case label ends with a colon.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    switch (x) {
    case 1 return 0;
    }
    return 1;
}
// CHECK: {{.*}}syn_case_no_colon.c:7:11: {{(fatal )?}}error:
