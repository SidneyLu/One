; Rule: A conditional branch takes an i1 condition.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i32 %c) {
entry:
  br i32 %c, label %a, label %b
a:
  ret i32 1
b:
  ret i32 2
}
