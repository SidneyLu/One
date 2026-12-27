# LLVM IR 文本子集

工具链各阶段之间用 LLVM IR 的**文本格式**（`.ll`）衔接：one-cc 产生它，one-opt 变换它，one-llc 把它编成汇编，one-lli 解释执行它。两条硬性要求：

1. 你的工具产生的 `.ll` 必须能被 LLVM 23 的 `opt`、`llc`、`lli` 原样接受（这样任何一级都能和 LLVM 互换）；
2. 你的工具必须接受 clang 和 opt 为 `tests/` 中的程序产生的 IR（只要求本文件列出的部分，其余属性和元数据解析后忽略）。

权威定义见 [LLVM Language Reference](https://llvm.org/docs/LangRef.html)。指针一律是**不透明指针** `ptr`（LLVM 15 起的默认形式）。

## 1. 模块结构

- `source_filename`、`target datalayout`、`target triple`（`aarch64-unknown-linux-gnu`）：必须能解析，datalayout 可以忽略（布局按 [abi.md](abi.md) 的 LP64）。
- 具名结构类型：`%struct.S = type { i32, ptr }`，以及紧凑结构 `<{ i8, i32 }>`。
- 全局变量：`@g = dso_local global i32 5, align 4`、`@.str = private unnamed_addr constant [6 x i8] c"hello\00", align 1`、`@e = external global i32`。链接属性：`private`、`internal`、默认（external）、`weak`；修饰 `dso_local`、`local_unnamed_addr`、`unnamed_addr`、`constant`、`align N`、`section "名字"`。
- 函数：`define [链接] [dso_local] 返回类型 @名字(参数) [属性组] { 基本块 }`，`declare` 声明外部函数，参数可以带变参 `...`。
- 解析后可以忽略的内容：属性组引用 `#0` 与 `attributes #0 = { ... }`、参数和返回值属性（`noundef nonnull noalias readonly writeonly captures(...) nocapture dereferenceable(N) align N signext zeroext dead_on_unwind writable range(...)` 等）、元数据（`!0 = ...`、`!llvm.module.flags`、`!llvm.ident`、指令后的 `, !tbaa !5`、`, !llvm.loop !7`）、注释 `;`。
- **不能忽略**的参数属性：`sret(T)`（AArch64 上该指针放在 **X8**，见 abi.md §3），`signext`/`zeroext`（调用者扩展参数）。

## 2. 类型

`void`、`i1`、`i8`、`i16`、`i32`、`i64`、`float`、`double`、`ptr`、`label`、数组 `[N x T]`、结构 `{ T, ... }`、具名结构、函数类型（出现在变参调用 `call i32 (ptr, ...) @printf(...)` 中）。阶段 F 增加定长向量 `<N x T>` 和可伸缩向量 `<vscale x N x T>`。

## 3. 值与常量

- 局部值 `%name` 或 `%N`：无名值（包括无名基本块）在函数内按出现顺序从参数开始连续编号，这是文本格式的硬性规则。全局值 `@name`。
- 常量：整数、`true`/`false`、浮点（十进制形式如 `1.500000e+00`，或十六进制 `0x3FF8000000000000`：`float` 常量也写成对应 `double` 的十六进制）、`null`、`undef`、`poison`、`zeroinitializer`、数组和结构常量、字符串 `c"...\0A\00"`（`\XX` 十六进制转义）。
- 常量表达式：`getelementptr inbounds (T, ptr @g, i64 ...)`（新版 LLVM 多写成 `i8` 偏移形式）、`ptrtoint`、`inttoptr`。

## 4. 指令

| 类别 | 指令（及须接受的标志） |
|---|---|
| 终结 | `ret`、`br`、`switch`、`unreachable` |
| 整数运算 | `add sub mul shl`（`nuw nsw`）、`udiv sdiv lshr ashr`（`exact`）、`urem srem and xor`、`or`（`disjoint`） |
| 浮点运算 | `fadd fsub fmul fdiv frem fneg`（快速数学标志 `nnan ninf nsz arcp contract afn reassoc fast` 可忽略） |
| 访存 | `alloca`（可带元素个数、`align`）、`load`/`store`（`volatile`、`align`）、`getelementptr`（`inbounds nuw nusw`） |
| 转换 | `trunc`（`nuw nsw`）、`zext`（`nneg`）、`sext`、`fptrunc`、`fpext`、`fptoui`、`fptosi`、`uitofp`（`nneg`）、`sitofp`、`ptrtoint`、`inttoptr`、`bitcast` |
| 比较 | `icmp eq ne ugt uge ult ule sgt sge slt sle`（`samesign`）、`fcmp` 的 16 种谓词 |
| 其他 | `phi`、`select`、`call`（`tail`/`notail`，直接与间接调用）、`freeze`、`extractvalue`、`insertvalue` |
| 阶段 F | `extractelement`、`insertelement`、`shufflevector` |

clang 会把小结构体参数和返回值“强制”成 `i64`、`[2 x i64]` 或浮点数组，所以后端必须处理以数组、结构为类型的参数和 `ret`，以及 `extractvalue`/`insertvalue`。

## 5. 内建函数（intrinsic）

必须支持：

- `llvm.memcpy.p0.p0.i64`、`llvm.memmove.p0.p0.i64`、`llvm.memset.p0.i64`
- `llvm.va_start.p0`、`llvm.va_end.p0`、`llvm.va_copy.p0`（LLVM 18 之前写作 `llvm.va_start`、`llvm.va_end`、`llvm.va_copy`）
- `llvm.lifetime.start.p0`、`llvm.lifetime.end.p0`（可以忽略）
- `llvm.smax/smin/umax/umin.iN`、`llvm.abs.iN`、`llvm.ctlz/cttz/ctpop.iN`、`llvm.bswap.iN`、`llvm.fshl/fshr.iN`、`llvm.trap`
- 阶段 E：`llvm.fmuladd.f32/f64`、`llvm.sqrt.f32/f64`、`llvm.fabs.f32/f64`、`llvm.minnum/maxnum`
- 阶段 F：`llvm.vscale.i64`、`llvm.get.active.lane.mask`、`llvm.masked.load/store`、`llvm.vector.reduce.add/smax/smin/umax/umin/fadd`，以及 ACLE 用到的 `llvm.aarch64.sve.*` 子集

`opt -O2` 可能产生上面没有列出的 intrinsic。`make golden` 会把 `tests/ir/` 中实际出现的指令和 intrinsic 统计到 `tests/ir/ir-report.txt`，那份清单就是 one-llc 必须覆盖的范围。

## 6. one-lli 的约定

- 执行 `i32 @main()` 或 `i32 @main(i32, ptr)`，以 `main` 的返回值作为退出码。
- 必须能调用这些外部函数：`putchar puts printf`（`%d %i %u %x %X %c %s %p %ld %lu %lld %llu %f %g %e %%`，含宽度、精度和 `0 -` 标志）`malloc calloc realloc free memcpy memmove memset memcmp strlen strcmp exit abort`。
- 参照物是 `lli -force-interpreter`（LLVM 的解释器，而不是 JIT），两者对同一个 `.ll` 的输出必须完全一致。

## 7. 文本输出

你的工具输出的 IR 不要求与 LLVM 的打印格式逐字相同；测试按语义检查（执行结果），或者用宽松的 FileCheck 模式（例如 mem2reg 之后 `CHECK-NOT: alloca`）。
