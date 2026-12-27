; Instruction selection: comparisons, conditional select and compare-and-branch.
; RUN: %llc -O2 -mtriple=aarch64-linux-gnu -mattr=+v9a,-fp-armv8,-neon,-sve -relocation-model=static %s -o - | FileCheck %s

; CHECK-LABEL: smax:
; CHECK: cmp {{w[0-9]+}}, {{w[0-9]+}}
; CHECK: csel {{w[0-9]+}}, {{w[0-9]+}}, {{w[0-9]+}}, {{gt|le|lt|ge}}
define i32 @smax(i32 %a, i32 %b) {
  %c = icmp sgt i32 %a, %b
  %r = select i1 %c, i32 %a, i32 %b
  ret i32 %r
}

; CHECK-LABEL: is_equal:
; CHECK: cmp {{x[0-9]+}}, {{x[0-9]+}}
; CHECK: cset {{w[0-9]+}}, eq
define i32 @is_equal(i64 %a, i64 %b) {
  %c = icmp eq i64 %a, %b
  %r = zext i1 %c to i32
  ret i32 %r
}

; CHECK-LABEL: below:
; CHECK: cmp {{w[0-9]+}}, {{w[0-9]+}}
; CHECK: cset {{w[0-9]+}}, {{lo|cc}}
define i32 @below(i32 %a, i32 %b) {
  %c = icmp ult i32 %a, %b
  %r = zext i1 %c to i32
  ret i32 %r
}

; comparisons against zero branch with cbz/cbnz
; CHECK-LABEL: null_check:
; CHECK: {{cbz|cbnz}} {{x[0-9]+}}, .LBB
define i32 @null_check(ptr %p) {
entry:
  %c = icmp eq ptr %p, null
  br i1 %c, label %null, label %load
load:
  %v = load i32, ptr %p, align 4
  ret i32 %v
null:
  ret i32 -1
}

; single-bit tests branch with tbz/tbnz
; CHECK-LABEL: bit_test:
; CHECK: {{tbz|tbnz}} {{w[0-9]+}}, #5, .LBB
declare void @g()
define void @bit_test(i32 %a) {
entry:
  %m = and i32 %a, 32
  %c = icmp eq i32 %m, 0
  br i1 %c, label %out, label %call
call:
  call void @g()
  br label %out
out:
  ret void
}

; comparisons with small constants use cmp #imm
; CHECK-LABEL: less_than_ten:
; CHECK: cmp {{w[0-9]+}}, #{{9|10}}
; CHECK: b.{{gt|ge|le|lt}} .LBB
define i32 @less_than_ten(i32 %a) {
entry:
  %c = icmp slt i32 %a, 10
  br i1 %c, label %small, label %big
small:
  call void @g()
  ret i32 1
big:
  ret i32 0
}
