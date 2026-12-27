; Rule: The entry block has no predecessors.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define void @f(i1 %c) {
entry:
  br i1 %c, label %entry, label %out
out:
  ret void
}
