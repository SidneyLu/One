; Rule: icmp compares two values of the same integer or pointer type.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i1 @f(i32 %a, ptr %p) {
entry:
  %c = icmp eq i32 %a, %p
  ret i1 %c
}
