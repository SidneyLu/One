; Instruction selection: fused and shifted arithmetic.
; RUN: %llc -O2 -mtriple=aarch64-linux-gnu -mattr=+v9a,-fp-armv8,-neon,-sve -relocation-model=static %s -o - | FileCheck %s

; CHECK-LABEL: madd64:
; CHECK: madd {{x[0-9]+}}, {{x[0-9]+}}, {{x[0-9]+}}, {{x[0-9]+}}
define i64 @madd64(i64 %a, i64 %b, i64 %c) {
  %m = mul i64 %a, %b
  %r = add i64 %m, %c
  ret i64 %r
}

; CHECK-LABEL: msub32:
; CHECK: msub {{w[0-9]+}}, {{w[0-9]+}}, {{w[0-9]+}}, {{w[0-9]+}}
define i32 @msub32(i32 %a, i32 %b, i32 %c) {
  %m = mul i32 %a, %b
  %r = sub i32 %c, %m
  ret i32 %r
}

; srem is sdiv followed by msub
; CHECK-LABEL: rem32:
; CHECK: sdiv [[Q:w[0-9]+]], [[A:w[0-9]+]], [[B:w[0-9]+]]
; CHECK: msub {{w[0-9]+}}, [[Q]], [[B]], [[A]]
define i32 @rem32(i32 %a, i32 %b) {
  %r = srem i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL: urem64:
; CHECK: udiv
; CHECK: msub
define i64 @urem64(i64 %a, i64 %b) {
  %r = urem i64 %a, %b
  ret i64 %r
}

; the shift folds into the add as a shifted-register operand
; CHECK-LABEL: add_lsl:
; CHECK: add {{x[0-9]+}}, {{x[0-9]+}}, {{x[0-9]+}}, lsl #3
define i64 @add_lsl(i64 %a, i64 %b) {
  %s = shl i64 %b, 3
  %r = add i64 %a, %s
  ret i64 %r
}

; CHECK-LABEL: sub_asr:
; CHECK: sub {{w[0-9]+}}, {{w[0-9]+}}, {{w[0-9]+}}, asr #2
define i32 @sub_asr(i32 %a, i32 %b) {
  %s = ashr i32 %b, 2
  %r = sub i32 %a, %s
  ret i32 %r
}

; CHECK-LABEL: neg64:
; CHECK: neg {{x[0-9]+}}, {{x[0-9]+}}
define i64 @neg64(i64 %a) {
  %r = sub i64 0, %a
  ret i64 %r
}

; 12-bit immediates, optionally shifted by 12
; CHECK-LABEL: add_imm:
; CHECK: add {{x[0-9]+}}, {{x[0-9]+}}, #4095
define i64 @add_imm(i64 %a) {
  %r = add i64 %a, 4095
  ret i64 %r
}

; CHECK-LABEL: add_imm_lsl12:
; CHECK: add {{x[0-9]+}}, {{x[0-9]+}}, #1, lsl #12
define i64 @add_imm_lsl12(i64 %a) {
  %r = add i64 %a, 4096
  ret i64 %r
}

; adding a negative constant becomes sub
; CHECK-LABEL: add_negimm:
; CHECK: sub {{w[0-9]+}}, {{w[0-9]+}}, #7
define i32 @add_negimm(i32 %a) {
  %r = add i32 %a, -7
  ret i32 %r
}
