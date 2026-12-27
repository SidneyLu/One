// Case values are integer constant expressions.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x, int y) {
    switch (x) {
    case y:
        return 1;
    }
    return 0;
}
// CHECK: {{.*}}sem_case_not_constant.c:7:10: {{(fatal )?}}error:
