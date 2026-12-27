// Every #if needs an #endif.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#if 1
int x;
// CHECK: {{.*}}pp_unterminated_if.c:5:2: {{(fatal )?}}error:
