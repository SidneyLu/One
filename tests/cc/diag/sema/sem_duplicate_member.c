// Member names are unique within a structure.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

struct s {
    int a;
    int a;
};
// CHECK: {{.*}}sem_duplicate_member.c:7:9: {{(fatal )?}}error:
