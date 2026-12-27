; Rule: A local name is defined once (SSA).
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i32 %a) {
entry:
  %x = add i32 %a, 1
  %x = add i32 %a, 2
  ret i32 %x
}
