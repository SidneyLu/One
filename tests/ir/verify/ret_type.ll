; Rule: ret must return the function's return type.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i64 %a) {
entry:
  ret i64 %a
}
