; Rule: Binary operators take two operands of the same type.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i32 %a, i64 %b) {
entry:
  %x = add i32 %a, %b
  ret i32 %x
}
