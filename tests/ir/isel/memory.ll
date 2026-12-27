; Instruction selection: addressing modes.
; RUN: %llc -O2 -mtriple=aarch64-linux-gnu -mattr=+v9a,-fp-armv8,-neon,-sve -relocation-model=static %s -o - | FileCheck %s

; scaled register offset
; CHECK-LABEL: load_index:
; CHECK: ldr {{x[0-9]+}}, [{{x[0-9]+}}, {{x[0-9]+}}, lsl #3]
define i64 @load_index(ptr %p, i64 %i) {
  %a = getelementptr inbounds i64, ptr %p, i64 %i
  %v = load i64, ptr %a, align 8
  ret i64 %v
}

; sign-extended 32-bit index
; CHECK-LABEL: load_sxtw:
; CHECK: ldr {{w[0-9]+}}, [{{x[0-9]+}}, {{w[0-9]+}}, sxtw #2]
define i32 @load_sxtw(ptr %p, i32 %i) {
  %e = sext i32 %i to i64
  %a = getelementptr inbounds i32, ptr %p, i64 %e
  %v = load i32, ptr %a, align 4
  ret i32 %v
}

; scaled unsigned immediate offset
; CHECK-LABEL: load_field:
; CHECK: ldr {{w[0-9]+}}, [{{x[0-9]+}}, #12]
define i32 @load_field(ptr %p) {
  %a = getelementptr inbounds i32, ptr %p, i64 3
  %v = load i32, ptr %a, align 4
  ret i32 %v
}

; narrow loads zero- or sign-extend
; CHECK-LABEL: load_byte_signed:
; CHECK: ldrsb {{w[0-9]+}}, [{{x[0-9]+}}, #1]
define i32 @load_byte_signed(ptr %p) {
  %a = getelementptr inbounds i8, ptr %p, i64 1
  %v = load i8, ptr %a, align 1
  %e = sext i8 %v to i32
  ret i32 %e
}

; CHECK-LABEL: load_half:
; CHECK: ldrh {{w[0-9]+}}, [{{x[0-9]+}}]
define i64 @load_half(ptr %p) {
  %v = load i16, ptr %p, align 2
  %e = zext i16 %v to i64
  ret i64 %e
}

; CHECK-LABEL: store_byte:
; CHECK: strb {{w[0-9]+}}, [{{x[0-9]+}}, #7]
define void @store_byte(ptr %p, i8 %v) {
  %a = getelementptr inbounds i8, ptr %p, i64 7
  store i8 %v, ptr %a, align 1
  ret void
}

; adjacent loads pair up
; CHECK-LABEL: load_pair:
; CHECK: ldp {{x[0-9]+}}, {{x[0-9]+}}, [{{x[0-9]+}}]
define i64 @load_pair(ptr %p) {
  %a1 = getelementptr inbounds i64, ptr %p, i64 1
  %x = load i64, ptr %p, align 8
  %y = load i64, ptr %a1, align 8
  %r = add i64 %x, %y
  ret i64 %r
}

; globals are addressed with adrp + :lo12:
@table = dso_local global [16 x i32] zeroinitializer
; CHECK-LABEL: load_global:
; CHECK: adrp [[R:x[0-9]+]], table
; CHECK: ldr {{w[0-9]+}}, [[[R]], :lo12:table+8]
define i32 @load_global() {
  %v = load i32, ptr getelementptr inbounds ([16 x i32], ptr @table, i64 0, i64 2), align 4
  ret i32 %v
}
