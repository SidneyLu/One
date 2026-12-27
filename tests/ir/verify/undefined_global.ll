; Rule: Every global must be defined or declared.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f() {
entry:
  %x = call i32 @missing(i32 1)
  ret i32 %x
}
