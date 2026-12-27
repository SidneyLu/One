; Rule: Only phi nodes may use their own value.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i32 %a) {
entry:
  br label %loop
loop:
  %x = add i32 %x, 1
  br label %loop
}
