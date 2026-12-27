// Case values are distinct.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    switch (x) {
    case 1:
        return 10;
    case 1:
        return 20;
    }
    return 0;
}
// CHECK: {{.*}}sem_duplicate_case.c:9:10: {{(fatal )?}}error:
