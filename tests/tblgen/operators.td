// Bang operators, lists, strings, conditionals and casts.
// RUN: %tblgen --print-records %s | FileCheck %s
// AUTOCHECK: %ref_tblgen --print-records %s

class Value<int v> {
  int V = v;
}

def Math {
  int a = !add(2, 3);
  int b = !sub(10, 4);
  int c = !mul(6, 7);
  int d = !shl(1, 12);
  int e = !srl(256, 4);
  int f = !and(0xf0, 0x3c);
  int g = !or(0xf0, 0x0f);
  int h = !xor(5, 3);
  bit i = !eq(3, 3);
  bit j = !ne(3, 4);
  bit k = !lt(1, 2);
  bit l = !gt(1, 2);
  bit m = !not(0);
  int n = !if(!eq(a, 5), 100, 200);
  string s = !strconcat("ab", "cd", "ef");
  int sz = !size([1, 2, 3, 4]);
  int hd = !head([7, 8, 9]);
  list<int> tl = !tail([7, 8, 9]);
  list<int> cat = !listconcat([1, 2], [3]);
  int cond = !cond(!lt(a, 0) : -1, !eq(a, 0) : 0, true : 1);
}

def Five : Value<5>;
def UseCast {
  int fromRecord = !cast<Value>("Five").V;
  string str = !cast<string>(42);
  Value rec = Five;
}
// CHECK: -------------{{[[:space:]]+}}Classes{{[[:space:]]+}}-----------------
// CHECK: class{{[[:space:]]+}}Value<int{{[[:space:]]+}}Value:v{{[[:space:]]+}}={{[[:space:]]+}}?>{{[[:space:]]+}}{
// CHECK: int{{[[:space:]]+}}V{{[[:space:]]+}}={{[[:space:]]+}}Value:v;
// CHECK: }
// CHECK: -------------{{[[:space:]]+}}Defs{{[[:space:]]+}}-----------------
// CHECK: def{{[[:space:]]+}}Five{{[[:space:]]+}}{{{[[:space:]]+}}//{{[[:space:]]+}}Value
// CHECK: int{{[[:space:]]+}}V{{[[:space:]]+}}={{[[:space:]]+}}5;
// CHECK: }
// CHECK: def{{[[:space:]]+}}Math{{[[:space:]]+}}{
// CHECK: int{{[[:space:]]+}}a{{[[:space:]]+}}={{[[:space:]]+}}5;
// CHECK: int{{[[:space:]]+}}b{{[[:space:]]+}}={{[[:space:]]+}}6;
// CHECK: int{{[[:space:]]+}}c{{[[:space:]]+}}={{[[:space:]]+}}42;
// CHECK: int{{[[:space:]]+}}d{{[[:space:]]+}}={{[[:space:]]+}}4096;
// CHECK: int{{[[:space:]]+}}e{{[[:space:]]+}}={{[[:space:]]+}}16;
// CHECK: int{{[[:space:]]+}}f{{[[:space:]]+}}={{[[:space:]]+}}48;
// CHECK: int{{[[:space:]]+}}g{{[[:space:]]+}}={{[[:space:]]+}}255;
// CHECK: int{{[[:space:]]+}}h{{[[:space:]]+}}={{[[:space:]]+}}6;
// CHECK: bit{{[[:space:]]+}}i{{[[:space:]]+}}={{[[:space:]]+}}1;
// CHECK: bit{{[[:space:]]+}}j{{[[:space:]]+}}={{[[:space:]]+}}1;
// CHECK: bit{{[[:space:]]+}}k{{[[:space:]]+}}={{[[:space:]]+}}1;
// CHECK: bit{{[[:space:]]+}}l{{[[:space:]]+}}={{[[:space:]]+}}0;
// CHECK: bit{{[[:space:]]+}}m{{[[:space:]]+}}={{[[:space:]]+}}1;
// CHECK: int{{[[:space:]]+}}n{{[[:space:]]+}}={{[[:space:]]+}}100;
// CHECK: string{{[[:space:]]+}}s{{[[:space:]]+}}={{[[:space:]]+}}"abcdef";
// CHECK: int{{[[:space:]]+}}sz{{[[:space:]]+}}={{[[:space:]]+}}4;
// CHECK: int{{[[:space:]]+}}hd{{[[:space:]]+}}={{[[:space:]]+}}7;
// CHECK: list<int>{{[[:space:]]+}}tl{{[[:space:]]+}}={{[[:space:]]+}}[8,{{[[:space:]]+}}9];
// CHECK: list<int>{{[[:space:]]+}}cat{{[[:space:]]+}}={{[[:space:]]+}}[1,{{[[:space:]]+}}2,{{[[:space:]]+}}3];
// CHECK: int{{[[:space:]]+}}cond{{[[:space:]]+}}={{[[:space:]]+}}1;
// CHECK: }
// CHECK: def{{[[:space:]]+}}UseCast{{[[:space:]]+}}{
// CHECK: int{{[[:space:]]+}}fromRecord{{[[:space:]]+}}={{[[:space:]]+}}5;
// CHECK: string{{[[:space:]]+}}str{{[[:space:]]+}}={{[[:space:]]+}}"42";
// CHECK: Value{{[[:space:]]+}}rec{{[[:space:]]+}}={{[[:space:]]+}}Five;
// CHECK: }
