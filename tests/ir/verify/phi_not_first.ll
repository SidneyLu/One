; Rule: Phi nodes are grouped at the top of their block.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define i32 @f(i1 %c, i32 %a) {
entry:
  br i1 %c, label %then, label %join
then:
  br label %join
join:
  %z = add i32 %a, 1
  %p = phi i32 [ %a, %entry ], [ %z, %then ]
  ret i32 %p
}
