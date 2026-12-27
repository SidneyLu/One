; Rule: getelementptr indices after the first walk into aggregate types.
; RUN: not %opt -passes=verify -disable-output %s 2>&1 | FileCheck %s
; CHECK: error:

define ptr @f(ptr %p) {
entry:
  %q = getelementptr i32, ptr %p, i64 0, i64 1
  ret ptr %q
}
