; Instruction selection: logical immediates, bit-field operations, extensions, constants.
; RUN: %llc -O2 -mtriple=aarch64-linux-gnu -mattr=+v9a,-fp-armv8,-neon,-sve -relocation-model=static %s -o - | FileCheck %s

; CHECK-LABEL: and_imm:
; CHECK: and {{x[0-9]+}}, {{x[0-9]+}}, #{{0xff00ff00ff00ff00|-71777214294589696}}
define i64 @and_imm(i64 %a) {
  %r = and i64 %a, -71777214294589696
  ret i64 %r
}

; CHECK-LABEL: orr_imm:
; CHECK: orr {{w[0-9]+}}, {{w[0-9]+}}, #{{0x3ffc|16380}}
define i32 @orr_imm(i32 %a) {
  %r = or i32 %a, 16380
  ret i32 %r
}

; CHECK-LABEL: extract:
; CHECK: ubfx {{x[0-9]+}}, {{x[0-9]+}}, #8, #8
define i64 @extract(i64 %a) {
  %s = lshr i64 %a, 8
  %r = and i64 %s, 255
  ret i64 %r
}

; CHECK-LABEL: extract_signed:
; CHECK: sbfx {{w[0-9]+}}, {{w[0-9]+}}, #4, #12
define i32 @extract_signed(i32 %a) {
  %s = shl i32 %a, 16
  %r = ashr i32 %s, 20
  ret i32 %r
}

; CHECK-LABEL: insert:
; CHECK: bfi {{w[0-9]+}}, {{w[0-9]+}}, #4, #4
define i32 @insert(i32 %a, i32 %b) {
  %bm = and i32 %b, 15
  %bs = shl i32 %bm, 4
  %am = and i32 %a, -241
  %r = or i32 %am, %bs
  ret i32 %r
}

; CHECK-LABEL: sext_word:
; CHECK: sxtw {{x[0-9]+}}, {{w[0-9]+}}
define i64 @sext_word(i32 %a) {
  %r = sext i32 %a to i64
  ret i64 %r
}

; CHECK-LABEL: zext_byte:
; CHECK: {{and w[0-9]+, w[0-9]+, #0xff|uxtb w[0-9]+, w[0-9]+}}
define i32 @zext_byte(i8 %a) {
  %r = zext i8 %a to i32
  ret i32 %r
}

; CHECK-LABEL: bic_reg:
; CHECK: bic {{x[0-9]+}}, {{x[0-9]+}}, {{x[0-9]+}}
define i64 @bic_reg(i64 %a, i64 %b) {
  %n = xor i64 %b, -1
  %r = and i64 %a, %n
  ret i64 %r
}

; CHECK-LABEL: rotate:
; CHECK: ror {{w[0-9]+}}, {{w[0-9]+}}, #{{7|25}}
define i32 @rotate(i32 %a) {
  %l = shl i32 %a, 7
  %h = lshr i32 %a, 25
  %r = or i32 %l, %h
  ret i32 %r
}

; 64-bit constants are built with mov (movz) and movk
; CHECK-LABEL: big_constant:
; CHECK: {{mov|movz}} x0, #{{0xdef0|57072}}
; CHECK: movk x0, #{{0x9abc|39612}}, lsl #16
; CHECK: movk x0, #{{0x5678|22136}}, lsl #32
; CHECK: movk x0, #{{0x1234|4660}}, lsl #48
define i64 @big_constant() {
  ret i64 1311768467463790320
}

; CHECK-LABEL: inverted_constant:
; CHECK: {{mov|movn}} {{w0, #-65536|w0, #0xffff0000|w0, #65535}}
define i32 @inverted_constant() {
  ret i32 -65536
}
