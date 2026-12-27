// Classes, template arguments, inheritance, field defaults and `let` overrides.
// RUN: %tblgen --print-records %s | FileCheck %s
// AUTOCHECK: %ref_tblgen --print-records %s

class Register<string n, int num> {
  string Name = n;
  int Num = num;
  bits<5> Encoding = num;
  int Size = 64;
}

class WReg<string n, int num> : Register<n, num> {
  let Size = 32;
}

def X0 : Register<"x0", 0>;
def X30 : Register<"x30", 30>;
def W7 : WReg<"w7", 7>;

let Size = 128 in
def Q1 : Register<"q1", 1>;

def Odd : Register<"odd", 3> {
  let Name = "renamed";
  int Extra = 99;
}
// CHECK: -------------{{[[:space:]]+}}Classes{{[[:space:]]+}}-----------------
// CHECK: class{{[[:space:]]+}}Register<string{{[[:space:]]+}}Register:n{{[[:space:]]+}}={{[[:space:]]+}}?,{{[[:space:]]+}}int{{[[:space:]]+}}Register:num{{[[:space:]]+}}={{[[:space:]]+}}?>{{[[:space:]]+}}{
// CHECK: string{{[[:space:]]+}}Name{{[[:space:]]+}}={{[[:space:]]+}}Register:n;
// CHECK: int{{[[:space:]]+}}Num{{[[:space:]]+}}={{[[:space:]]+}}Register:num;
// CHECK: bits<5>{{[[:space:]]+}}Encoding{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}!cast<bits<5>>(Register:num){4},{{[[:space:]]+}}!cast<bits<5>>(Register:num){3},{{[[:space:]]+}}!cast<bits<5>>(Register:num){2},{{[[:space:]]+}}!cast<bits<5>>(Register:num){1},{{[[:space:]]+}}!cast<bits<5>>(Register:num){0}{{[[:space:]]+}}};
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}64;
// CHECK: }
// CHECK: class{{[[:space:]]+}}WReg<string{{[[:space:]]+}}WReg:n{{[[:space:]]+}}={{[[:space:]]+}}?,{{[[:space:]]+}}int{{[[:space:]]+}}WReg:num{{[[:space:]]+}}={{[[:space:]]+}}?>{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Register
// CHECK: string{{[[:space:]]+}}Name{{[[:space:]]+}}={{[[:space:]]+}}WReg:n;
// CHECK: int{{[[:space:]]+}}Num{{[[:space:]]+}}={{[[:space:]]+}}WReg:num;
// CHECK: bits<5>{{[[:space:]]+}}Encoding{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}!cast<bits<5>>(WReg:num){4},{{[[:space:]]+}}!cast<bits<5>>(WReg:num){3},{{[[:space:]]+}}!cast<bits<5>>(WReg:num){2},{{[[:space:]]+}}!cast<bits<5>>(WReg:num){1},{{[[:space:]]+}}!cast<bits<5>>(WReg:num){0}{{[[:space:]]+}}};
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}32;
// CHECK: }
// CHECK: -------------{{[[:space:]]+}}Defs{{[[:space:]]+}}-----------------
// CHECK: def{{[[:space:]]+}}Odd{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Register
// CHECK: string{{[[:space:]]+}}Name{{[[:space:]]+}}={{[[:space:]]+}}"renamed";
// CHECK: int{{[[:space:]]+}}Num{{[[:space:]]+}}={{[[:space:]]+}}3;
// CHECK: bits<5>{{[[:space:]]+}}Encoding{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}1{{[[:space:]]+}}};
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}64;
// CHECK: int{{[[:space:]]+}}Extra{{[[:space:]]+}}={{[[:space:]]+}}99;
// CHECK: }
// CHECK: def{{[[:space:]]+}}Q1{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Register
// CHECK: string{{[[:space:]]+}}Name{{[[:space:]]+}}={{[[:space:]]+}}"q1";
// CHECK: int{{[[:space:]]+}}Num{{[[:space:]]+}}={{[[:space:]]+}}1;
// CHECK: bits<5>{{[[:space:]]+}}Encoding{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1{{[[:space:]]+}}};
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}128;
// CHECK: }
// CHECK: def{{[[:space:]]+}}W7{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Register{{[[:space:]]+}}WReg
// CHECK: string{{[[:space:]]+}}Name{{[[:space:]]+}}={{[[:space:]]+}}"w7";
// CHECK: int{{[[:space:]]+}}Num{{[[:space:]]+}}={{[[:space:]]+}}7;
// CHECK: bits<5>{{[[:space:]]+}}Encoding{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}1,{{[[:space:]]+}}1,{{[[:space:]]+}}1{{[[:space:]]+}}};
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}32;
// CHECK: }
// CHECK: def{{[[:space:]]+}}X0{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Register
// CHECK: string{{[[:space:]]+}}Name{{[[:space:]]+}}={{[[:space:]]+}}"x0";
// CHECK: int{{[[:space:]]+}}Num{{[[:space:]]+}}={{[[:space:]]+}}0;
// CHECK: bits<5>{{[[:space:]]+}}Encoding{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}64;
// CHECK: }
// CHECK: def{{[[:space:]]+}}X30{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Register
// CHECK: string{{[[:space:]]+}}Name{{[[:space:]]+}}={{[[:space:]]+}}"x30";
// CHECK: int{{[[:space:]]+}}Num{{[[:space:]]+}}={{[[:space:]]+}}30;
// CHECK: bits<5>{{[[:space:]]+}}Encoding{{[[:space:]]+}}={{[[:space:]]+}}{{{[[:space:]]+}}1,{{[[:space:]]+}}1,{{[[:space:]]+}}1,{{[[:space:]]+}}1,{{[[:space:]]+}}0{{[[:space:]]+}}};
// CHECK: int{{[[:space:]]+}}Size{{[[:space:]]+}}={{[[:space:]]+}}64;
// CHECK: }
