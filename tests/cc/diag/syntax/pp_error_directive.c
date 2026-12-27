// #error stops the compilation with its message.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#define PLATFORM 3
#if PLATFORM != 1
#error "configuration not supported"
#endif
// CHECK: {{.*}}pp_error_directive.c:7:2: {{(fatal )?}}error:
