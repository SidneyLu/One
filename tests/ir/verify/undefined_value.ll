; Rule: Every local value must be defined.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i32 %a) {
entry:
  %x = add i32 %a, %nope
  ret i32 %x
}
