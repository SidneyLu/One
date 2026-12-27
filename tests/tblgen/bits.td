// Bit strings, slices and the encoding pattern used by instruction descriptions.
// RUN: %tblgen --print-records %s | FileCheck %s
// AUTOCHECK: %ref_tblgen --print-records %s

class Inst<bits<8> op> {
  bits<32> Inst;
  bits<5> Rd = 0;
  bits<5> Rn = 0;
  bits<12> Imm = 0;
  let Inst{31-24} = op;
  let Inst{21-10} = Imm;
  let Inst{9-5} = Rn;
  let Inst{4-0} = Rd;
  let Inst{23-22} = 0b01;
}

def ADDXri : Inst<0x91> {
  let Rd = 3;
  let Rn = 4;
  let Imm = 0x10;
}

def SUBXri : Inst<0xd1>;

def Literal {
  bits<4> a = { 1, 0, 1, 1 };
  bits<8> b = 0xa5;
  bits<4> c = b{7-4};
  bits<4> d = b{0-3};
  bit e = b{0};
}
// CHECK: -------------{{[[:space:]]+}}Classes{{[[:space:]]+}}-----------------
// CHECK: class{{[[:space:]]+}}Inst<bits<8>{{[[:space:]]+}}Inst:op{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}?,{{[[:space:]]+}}?,{{[[:space:]]+}}?,{{[[:space:]]+}}?,{{[[:space:]]+}}?,{{[[:space:]]+}}?,{{[[:space:]]+}}?,{{[[:space:]]+}}?{{[[:space:]]+}}}>{{[[:space:]]+}}{
// CHECK: bits<32>{{[[:space:]]+}}Inst{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}Inst:op{7},{{[[:space:]]+}}Inst:op{6},{{[[:space:]]+}}Inst:op{5},{{[[:space:]]+}}Inst:op{4},{{[[:space:]]+}}Inst:op{3},{{[[:space:]]+}}Inst:op{2},{{[[:space:]]+}}Inst:op{1},{{[[:space:]]+}}Inst:op{0},{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}Imm{11},{{[[:space:]]+}}Imm{10},{{[[:space:]]+}}Imm{9},{{[[:space:]]+}}Imm{8},{{[[:space:]]+}}Imm{7},{{[[:space:]]+}}Imm{6},{{[[:space:]]+}}Imm{5},{{[[:space:]]+}}Imm{4},{{[[:space:]]+}}Imm{3},{{[[:space:]]+}}Imm{2},{{[[:space:]]+}}Imm{1},{{[[:space:]]+}}Imm{0},{{[[:space:]]+}}Rn{4},{{[[:space:]]+}}Rn{3},{{[[:space:]]+}}Rn{2},{{[[:space:]]+}}Rn{1},{{[[:space:]]+}}Rn{0},{{[[:space:]]+}}Rd{4},{{[[:space:]]+}}Rd{3},{{[[:space:]]+}}Rd{2},{{[[:space:]]+}}Rd{1},{{[[:space:]]+}}Rd{0}{{[[:space:]]+}}};
// CHECK: bits<5>{{[[:space:]]+}}Rd{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: bits<5>{{[[:space:]]+}}Rn{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: bits<12>{{[[:space:]]+}}Imm{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: }
// CHECK: -------------{{[[:space:]]+}}Defs{{[[:space:]]+}}-----------------
// CHECK: def{{[[:space:]]+}}ADDXri{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Inst
// CHECK: bits<32>{{[[:space:]]+}}Inst{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}1{{[[:space:]]+}}};
// CHECK: bits<5>{{[[:space:]]+}}Rd{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}1{{[[:space:]]+}}};
// CHECK: bits<5>{{[[:space:]]+}}Rn{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: bits<12>{{[[:space:]]+}}Imm{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: }
// CHECK: def{{[[:space:]]+}}Literal{{[[:space:]]+}}{
// CHECK: bits<4>{{[[:space:]]+}}a{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}1{{[[:space:]]+}}};
// CHECK: bits<8>{{[[:space:]]+}}b{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}1{{[[:space:]]+}}};
// CHECK: bits<4>{{[[:space:]]+}}c{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: bits<4>{{[[:space:]]+}}d{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: bit{{[[:space:]]+}}e{{[[:space:]]+}}={{[[:space:]]+}}1;
// CHECK: }
// CHECK: def{{[[:space:]]+}}SUBXri{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Inst
// CHECK: bits<32>{{[[:space:]]+}}Inst{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}1,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: bits<5>{{[[:space:]]+}}Rd{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: bits<5>{{[[:space:]]+}}Rn{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: bits<12>{{[[:space:]]+}}Imm{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: }
