// continue is only valid in a loop.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

int f(int x) {
    switch (x) {
    case 1:
        continue;
    }
    return 0;
}
// CHECK: {{.*}}sem_continue_outside.c:8:9: {{(fatal )?}}error:
