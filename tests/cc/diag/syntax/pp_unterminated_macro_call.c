// A macro invocation needs its closing parenthesis.
// RUN: not %cc --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | FileCheck %s
// AUTOCHECK: not %clang --target=aarch64-linux-gnu -ffreestanding -fsyntax-only %s 2>&1 | grep -m1 error:

#define F(x) x
int y = F(1;
// CHECK: {{.*}}pp_unterminated_macro_call.c:6:9: {{(fatal )?}}error:
