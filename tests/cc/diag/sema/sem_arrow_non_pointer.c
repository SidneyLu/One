// -> needs a pointer to a structure.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

struct p {
    int x;
};
int f(struct p v) {
    return v->x;
}
// CHECK: {{.*}}sem_arrow_non_pointer.c:9:13: {{(fatal )?}}error:
