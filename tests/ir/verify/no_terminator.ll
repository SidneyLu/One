; Rule: Every basic block ends with a terminator.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i32 %a) {
entry:
  %x = add i32 %a, 1
}
