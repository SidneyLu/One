// Members must exist.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

struct p {
    int x;
};
int f(struct p v) {
    return v.z;
}
// CHECK: {{.*}}sem_no_member.c:9:14: {{(fatal )?}}error:
