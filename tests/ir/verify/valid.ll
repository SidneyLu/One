; A valid module: verify succeeds and prints nothing.
; RUN: %opt -passes=verify -disable-output %s 2>&1 | count 0
@counter = global i32 0
@msg = private constant [4 x i8] c"ok\0A\00"

declare i32 @printf(ptr, ...)

define i32 @sum(ptr %a, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i1, %body ]
  %s = phi i32 [ 0, %entry ], [ %s1, %body ]
  %done = icmp sge i32 %i, %n
  br i1 %done, label %exit, label %body
body:
  %idx = sext i32 %i to i64
  %p = getelementptr inbounds i32, ptr %a, i64 %idx
  %v = load i32, ptr %p, align 4
  %s1 = add nsw i32 %s, %v
  %i1 = add nsw i32 %i, 1
  br label %loop
exit:
  ret i32 %s
}

define i32 @main() {
entry:
  %arr = alloca [4 x i32], align 4
  store i32 1, ptr %arr, align 4
  %r = call i32 @sum(ptr %arr, i32 1)
  %old = load i32, ptr @counter, align 4
  %new = add i32 %old, %r
  store i32 %new, ptr @counter, align 4
  %0 = call i32 (ptr, ...) @printf(ptr @msg)
  switch i32 %r, label %other [ i32 1, label %one ]
one:
  ret i32 0
other:
  unreachable
}
