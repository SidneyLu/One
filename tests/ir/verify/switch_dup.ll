; Rule: Switch case values are distinct.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i32 %a) {
entry:
  switch i32 %a, label %d [ i32 1, label %one
                            i32 1, label %two ]
one:
  ret i32 10
two:
  ret i32 20
d:
  ret i32 0
}
