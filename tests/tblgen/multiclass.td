// multiclass/defm, foreach and nested let.
// RUN: %tblgen --print-records %s | FileCheck %s
// AUTOCHECK: %ref_tblgen --print-records %s

class Op<string asm, int size> {
  string AsmString = asm;
  int Size = size;
}

multiclass AddSub<string mnemonic> {
  def Wri : Op<!strconcat(mnemonic, " w, w, #imm"), 32>;
  def Xri : Op<!strconcat(mnemonic, " x, x, #imm"), 64>;
}

defm ADD : AddSub<"add">;
defm SUB : AddSub<"sub">;

foreach i = 0-3 in
def R#i : Op<"r" # i, !mul(i, 8)>;

foreach n = [ "lsl", "lsr" ] in
def SHIFT_#n : Op<n, 0>;

let Size = 16 in {
  def H1 : Op<"h1", 0>;
  let AsmString = "inner" in
  def H2 : Op<"h2", 0>;
}
// CHECK: -------------{{[[:space:]]+}}Classes{{[[:space:]]+}}-----------------
// CHECK: class{{[[:space:]]+}}Op<string{{[[:space:]]+}}Op:asm{{[[:space:]]+}}={{[[:space:]]+}}?,{{[[:space:]]+}}int{{[[:space:]]+}}Op:size{{[[:space:]]+}}={{[[:space:]]+}}?>{{[[:space:]]+}}{
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}Op:asm;
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}Op:size;
// CHECK: }
// CHECK: -------------{{[[:space:]]+}}Defs{{[[:space:]]+}}-----------------
// CHECK: def{{[[:space:]]+}}ADDWri{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"add{{[[:space:]]+}}w,{{[[:space:]]+}}w,{{[[:space:]]+}}#imm";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}32;
// CHECK: }
// CHECK: def{{[[:space:]]+}}ADDXri{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"add{{[[:space:]]+}}x,{{[[:space:]]+}}x,{{[[:space:]]+}}#imm";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}64;
// CHECK: }
// CHECK: def{{[[:space:]]+}}H1{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"h1";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}16;
// CHECK: }
// CHECK: def{{[[:space:]]+}}H2{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"inner";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}16;
// CHECK: }
// CHECK: def{{[[:space:]]+}}R0{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"r0";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}0;
// CHECK: }
// CHECK: def{{[[:space:]]+}}R1{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"r1";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}8;
// CHECK: }
// CHECK: def{{[[:space:]]+}}R2{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"r2";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}16;
// CHECK: }
// CHECK: def{{[[:space:]]+}}R3{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"r3";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}24;
// CHECK: }
// CHECK: def{{[[:space:]]+}}SHIFT_lsl{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"lsl";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}0;
// CHECK: }
// CHECK: def{{[[:space:]]+}}SHIFT_lsr{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"lsr";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}0;
// CHECK: }
// CHECK: def{{[[:space:]]+}}SUBWri{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"sub{{[[:space:]]+}}w,{{[[:space:]]+}}w,{{[[:space:]]+}}#imm";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}32;
// CHECK: }
// CHECK: def{{[[:space:]]+}}SUBXri{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Op
// CHECK: string{{[[:space:]]+}}AsmString{{[[:space:]]+}}={{[[:space:]]+}}"sub{{[[:space:]]+}}x,{{[[:space:]]+}}x,{{[[:space:]]+}}#imm";
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}64;
// CHECK: }
