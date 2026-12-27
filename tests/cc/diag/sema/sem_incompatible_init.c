// Initializers must convert to the object type.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

struct a {
    int x;
};
int f(struct a s) {
    int v = s;
    return v;
}
// CHECK: {{.*}}sem_incompatible_init.c:9:9: {{(fatal )?}}error:
