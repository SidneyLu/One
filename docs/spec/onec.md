# OneC：编译器源语言与自举编码约束

OneC 是 C11 的子集，加上少量 GNU 扩展。one-cc 编译 OneC；**所有将来要被 one-cc 编译的代码**（工具链自身、one-libc、OneOS 内核、用户程序、桌面应用）都必须只用 OneC，这是 tc-14 能够自举、能够用自研工具链重建整个 OneOS 的前提。`tests/cc/` 按下面的阶段组织。

## 1. 分阶段的语言特性

**阶段 A（tc-07、tc-08 起步）**：`int`、`long`、`void`；局部与全局变量、`const`；一维和多维数组（含 `{...}` 初始化）；函数（最多 8 个整数参数）与递归，以及与定义同形、以分号结尾的函数声明（测试用它声明 `putint` 等输出函数，也用于相互递归）；运算符 `+ - * / %`、比较、`&& || !`、`& | ^ ~ << >>`、赋值与复合赋值、`++ --`、`?:`、逗号；语句 `if/else`、`while`、`for`、`do-while`、`break`、`continue`、`return`、复合语句；十进制/十六进制/八进制整数常量及 `U/L/LL` 后缀。

**阶段 B**：指针（多级指针、指针算术与比较、`void *`）、`&` 与 `*`；`char`（无符号）、`signed/unsigned char`、`short`、`unsigned` 系列、`long long`、`_Bool`；字符串和字符字面量（转义 `\n \t \r \\ \' \" \0 \xHH \ooo`）；`sizeof`；强制类型转换、整数提升与常用算术转换；`switch/case/default`；`goto` 与标号；函数原型、`extern`、`static`（全局与局部）。

**阶段 C**：`struct`/`union`（嵌套、自引用、匿名成员）、`enum`、`typedef`；函数指针（含函数指针数组与回调）；结构体赋值，按值传递与返回结构体（遵循 [abi.md](abi.md) §3）；初始化器：嵌套花括号、指定初始化器（`.field =`、`[index] =`）、用字符串初始化字符数组、复合字面量；`volatile`、`restrict`、`inline`（接受，可忽略）；灵活数组成员；变参函数（`...` 与 `stdarg.h`）；`__func__`；`_Static_assert`；`_Alignof`；属性 `__attribute__((packed))`、`aligned(N)`、`noreturn`、`unused`、`weak`、`section("name")`。

**阶段 D**：预处理器：`#include "..."` 与 `<...>`（`-I`、`-isystem` 搜索路径）、对象宏与函数宏（含变参宏 `__VA_ARGS__`）、`#` 字符串化、`##` 拼接、`#undef`、`#if/#ifdef/#ifndef/#elif/#else/#endif` 与 `defined`、整数常量表达式、`#error`、`#pragma once`；多文件分别编译后链接。预定义宏：`__FILE__ __LINE__ __STDC__=1 __STDC_VERSION__=201112L __STDC_HOSTED__ __aarch64__=1 __AARCH64EL__=1 __LP64__=1 __CHAR_UNSIGNED__=1 __SIZEOF_POINTER__=8 __SIZEOF_LONG__=8 __SIZEOF_INT__=4 __ONEC__=1`；按特性级别定义 `__ARM_FP`（fp 起）、`__ARM_NEON`（neon 起）、`__ARM_FEATURE_SVE`、`__ARM_FEATURE_SVE2`（sve2）。

**阶段 E（tc-12）**：`float`、`double`：运算、与整数互转、比较（含无序比较 NaN）、十进制与十六进制浮点常量；按 AAPCS64 传递和返回（含 HFA）；变参中 `float` 提升为 `double`；`__builtin_sqrt`/`__builtin_sqrtf`。

**阶段 F（tc-13）**：
- `<arm_neon.h>` 的子集：类型 `int8x16_t … int64x2_t`、`uint*`、`float32x4_t`、`float64x2_t`；`vld1q_* vst1q_* vaddq_* vsubq_* vmulq_* vmlaq_* vdupq_n_* vgetq_lane_* vsetq_lane_* vaddvq_* vmaxq_* vminq_* vcgtq_* vceqq_* vbslq_* vandq_* vorrq_* veorq_*`。
- `<arm_sve.h>` 的子集：无尺寸类型 `svint8_t … svfloat64_t`、`svbool_t`（只能作局部变量、参数和返回值，不能放进结构体或数组，不能 `sizeof`）；`svcnt[bhwd] svptrue_b[8|16|32|64] svwhilelt_b32 / b64 svld1 svst1 svadd/svsub/svmul/svmla/svmax/svmin`（`_x/_m/_z` 形式）`svdup_n svaddv svcmpeq/svcmpgt svsel svptest_any/first svcntp svqadd`（SVE2）。
- `-O2` 下的自动向量化：可数循环、单位步长访问、除归约外无循环携带依赖（tc-13）。这类循环的汇编里要有 `whilelo` 谓词化的循环体（参照工具链让 LLVM 使用 `-tail-folding-policy=prefer-fold-tail`，避免生成无谓词的 `ptrue` 主循环）。

## 2. 不属于 OneC

变长数组、`_Complex`、`_Generic`、`_Atomic` 与线程、位域、`long double`、K&R 风格函数定义、三字符组/双字符组、宽字符与 `L"..."`、`alloca`、嵌套函数、语句表达式 `({...})`、`typeof`、标号地址、`__int128`、范围初始化 `[a ... b]`、`case` 范围、零长度数组，以及**任何形式的内联汇编**。

允许的内建函数：`__builtin_va_list/va_start/va_arg/va_end/va_copy`、`__builtin_offsetof`、`__builtin_expect`、`__builtin_unreachable`、`__builtin_trap`、`__builtin_memcpy/memset`（可以降级为库调用）、`__builtin_clz/ctz/popcount`（含 `l`、`ll` 变体）、`__builtin_bswap16/32/64`，以及阶段 E 的 `__builtin_sqrt/sqrtf`。

## 3. one-cc 自带的头文件

独立环境头文件 `stddef.h stdarg.h stdbool.h stdint.h limits.h float.h`，以及 `arm_neon.h arm_sve.h`。编译裸机代码和 C 测试（`-ffreestanding`）时只用它们；托管环境下 one-libc 提供同名头文件，两边的定义必须一致。

## 4. 自举编码约束

适用于工具链、one-libc、内核、用户程序和桌面应用：

1. 只用 OneC（上面第 1、2 节）。
2. 只调用 [libc.md](libc.md) 中列出的库函数，因为自举后的工具链要链接 one-libc 在 OneOS 上运行。不要包含宿主系统特有的头文件。
3. 不用内联汇编：系统寄存器访问、上下文切换、异常向量、`setjmp` 等写在 `.S`/`.s` 文件里，并且只用 one-mc 支持的汇编语法（[tool-cli.md](tool-cli.md)）。
4. 内核的 C 代码按 `KERNEL_FEATURES=int` 编译，不使用浮点和 SIMD 类型；访问 MMIO 用 `volatile`。
5. 不依赖未规定的求值顺序、有符号溢出等未定义行为：one-cc 与 clang 的结果必须一致，差分测试才有意义。

## 5. one-cc 的输出

- `-S -emit-llvm`：[llvm-ir-subset.md](llvm-ir-subset.md) 规定的 IR 文本，可以直接交给 `opt`/`llc`/`lli`；
- `-S`：one-mc 和 llvm-mc 都能汇编的汇编文本；
- 诊断：`文件:行:列: error: 消息`（还有 `warning:`、`note:`），行列号与 clang 一致；出错时退出码为 1。
