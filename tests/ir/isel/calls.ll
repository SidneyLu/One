; Instruction selection and frame lowering: calls, frames and tail calls (AAPCS64).
; Functions carry "frame-pointer"="non-leaf", as clang emits for aarch64-linux.
; RUN: %llc -O2 -mtriple=aarch64-linux-gnu -mattr=+v9a,-fp-armv8,-neon,-sve -relocation-model=static %s -o - | FileCheck %s

declare i64 @callee(i64, i64)
declare i64 @many(i64, i64, i64, i64, i64, i64, i64, i64, i64, i64)
declare void @fill(ptr)

; a non-leaf function saves the frame record and restores it
; CHECK-LABEL: nonleaf:
; CHECK: stp x29, x30, [sp, #-{{[0-9]+}}]!
; CHECK: bl callee
; CHECK: ldp x29, x30, [sp], #{{[0-9]+}}
; CHECK: ret
define i64 @nonleaf(i64 %a) #0 {
  %r = call i64 @callee(i64 %a, i64 1)
  %s = add i64 %r, %a
  ret i64 %s
}

; arguments beyond x7 go on the stack
; CHECK-LABEL: stack_args:
; CHECK-DAG: mov {{w|x}}{{[0-9]+}}, #9
; CHECK-DAG: mov {{w|x}}{{[0-9]+}}, #10
; CHECK-DAG: st{{r|p}} {{x[0-9]+}}, {{.*}}[sp]
; CHECK: bl many
define i64 @stack_args() #0 {
  %r = call i64 @many(i64 1, i64 2, i64 3, i64 4, i64 5, i64 6, i64 7, i64 8, i64 9, i64 10)
  ret i64 %r
}

; a call in tail position becomes a branch
; CHECK-LABEL: tail:
; CHECK-NOT: bl
; CHECK: b callee
define i64 @tail(i64 %a, i64 %b) #0 {
  %r = tail call i64 @callee(i64 %b, i64 %a)
  ret i64 %r
}

; a leaf function needs no frame record
; CHECK-LABEL: leaf:
; CHECK-NOT: stp x29
; CHECK: ret
define i64 @leaf(i64 %a) #0 {
  %r = mul i64 %a, %a
  ret i64 %r
}

; a large local array is addressed off sp
; CHECK-LABEL: locals:
; CHECK: sub sp, sp, #{{[0-9]+}}
; CHECK: bl fill
define i32 @locals() #0 {
  %buf = alloca [64 x i32], align 4
  call void @fill(ptr %buf)
  %p = getelementptr inbounds [64 x i32], ptr %buf, i64 0, i64 5
  %v = load i32, ptr %p, align 4
  ret i32 %v
}

attributes #0 = { "frame-pointer"="non-leaf" }
