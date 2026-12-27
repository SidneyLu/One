; Rule: The address operand of store is a ptr.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define void @f(i32 %v, i64 %p) {
entry:
  store i32 %v, i64 %p
  ret void
}
