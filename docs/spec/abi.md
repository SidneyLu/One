# ABI：数据模型、调用约定、ELF 与进程启动

权威定义：Arm 的 [AAPCS64](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst) 和 [ELF for the Arm 64-bit Architecture](https://github.com/ARM-software/abi-aa/blob/main/aaelf64/aaelf64.rst)。One 完全遵循它们（Linux 变体，不是 Apple 变体），所以你的工具产出的目标文件可以和 clang/LLVM 产出的混合链接，这是差分测试的基础。下面列出 OneC 用到的部分。

## 1. 数据模型（LP64，小端）

| 类型 | 大小 | 对齐 | 备注 |
|---|---|---|---|
| `char` | 1 | 1 | **无符号**（AArch64 的规定，与 x86 不同） |
| `signed char` / `unsigned char` / `_Bool` | 1 | 1 | |
| `short` | 2 | 2 | |
| `int` | 4 | 4 | |
| `long`、`long long` | 8 | 8 | |
| 指针、`size_t`（`unsigned long`）、`ptrdiff_t`（`long`） | 8 | 8 | |
| `float` | 4 | 4 | IEEE 754 binary32 |
| `double` | 8 | 8 | IEEE 754 binary64 |
| `long double` | 16 | 16 | binary128，OneC 不支持 |
| SVE 无尺寸类型（`svint32_t` 等） | VL/8 | 16 | 只能作局部变量和参数 |

结构体按成员自然对齐布局，整体大小向上取整到最大对齐；`__attribute__((packed))` 去掉填充，`aligned(N)` 提高对齐。OneC 不支持位域。

## 2. 寄存器

| 寄存器 | 用途 | 跨调用保存 |
|---|---|---|
| X0–X7 | 参数与返回值 | 调用者保存 |
| X8 | 大结构体返回值的地址 | 调用者保存 |
| X9–X15 | 临时 | 调用者保存 |
| X16–X17（IP0/IP1） | 链接器跳板、临时 | 调用者保存 |
| X18 | 平台寄存器：One 中**不使用** | |
| X19–X28 | 通用 | **被调用者保存** |
| X29（FP） | 帧指针，指向帧记录 `{X29, X30}` | 被调用者保存 |
| X30（LR） | 返回地址 | |
| SP | 栈指针，调用边界 16 字节对齐 | |
| V0–V7 | 浮点/SIMD 参数与返回值 | 调用者保存 |
| V8–V15 | 浮点/SIMD | 低 64 位被调用者保存 |
| V16–V31 | 临时 | 调用者保存 |
| Z0–Z31、P0–P15、FFR | SVE | 普通函数中全部调用者保存；有 SVE 类型参数的函数遵循 SVE PCS（Z8–Z23、P4–P15 由被调用者保存） |

建议每个函数都建立帧记录（`stp x29, x30, [sp, #-N]!; mov x29, sp`），OneOS 的 panic 依靠它打印调用栈。

## 3. 参数传递与返回（AAPCS64 规则的 OneC 子集）

1. 整数和指针（不足 8 字节时，调用者按类型做符号或零扩展）：用下一个空闲的 X 寄存器，8 个用完后放栈上（每个占 8 字节槽，按自然对齐）。
2. `float`/`double`：用下一个空闲的 V 寄存器（V0–V7），用完后放栈上。
3. 结构体或联合：
   - **同构浮点聚合（HFA）**，即 1–4 个同类型浮点成员：若剩余 V 寄存器够用，放在连续的 V 寄存器中，否则整体放栈上（并且不再使用 V 寄存器）；
   - 其他不超过 16 字节的：放在 1–2 个 X 寄存器中（16 字节对齐的类型从偶数号寄存器开始），寄存器不够时整体放栈上；
   - 超过 16 字节的：调用者复制一份，传递它的地址。
4. 返回值：整数和指针在 X0，浮点在 V0，HFA 在 V0–V3，不超过 16 字节的聚合在 X0–X1，更大的由调用者在 X8 中给出缓冲区地址。
5. 变参函数：命名参数和可变参数的传递方式与普通函数相同。`va_list` 是 32 字节的结构：

   ```c
   typedef struct {
       void *__stack;   /* 下一个栈上参数 */
       void *__gr_top;  /* 通用寄存器保存区的末尾 */
       void *__vr_top;  /* FP/SIMD 寄存器保存区的末尾 */
       int   __gr_offs; /* -(8 - 已用通用寄存器数) * 8 */
       int   __vr_offs; /* -(8 - 已用 V 寄存器数) * 16 */
   } va_list;
   ```

   变参函数的序言把 X0–X7（以及启用浮点时的 Q0–Q7）保存到保存区；`va_arg` 先查寄存器保存区，用完再从 `__stack` 取。

## 4. ELF 约定

- ELF64、小端、`EM_AARCH64`（183）；目标文件为 `ET_REL`，可执行文件为 `ET_EXEC`（只做静态链接，没有 `PT_INTERP`/`PT_DYNAMIC`，不需要 PIC、GOT、PLT、TLS）。
- 所有 C 代码以 `-fno-pic -fno-pie -fno-asynchronous-unwind-tables` 编译，因此目标文件中只会出现下列节：`.text*`、`.rodata*`（含可合并的 `.rodata.str1.1`，one-ld 可以当普通节处理）、`.data*`、`.bss*`、`.note.GNU-stack`、`.comment`、`.llvm_addrsig`（可忽略）、`.symtab`、`.strtab`、`.shstrtab`、`.rela.*`。
- 符号：绑定 LOCAL/GLOBAL/WEAK；类型 NOTYPE/OBJECT/FUNC/SECTION/FILE；特殊节号 UNDEF/ABS（OneC 不产生 COMMON）。
- one-mc 必须能产生、one-ld 必须能处理的重定位（全部为 RELA）：

| 编号 | 名称 | 用途 |
|---|---|---|
| 257 | `R_AARCH64_ABS64` | 数据中的 64 位地址 |
| 258 | `R_AARCH64_ABS32` | 数据中的 32 位地址（必须检查溢出） |
| 260 | `R_AARCH64_PREL64` | 64 位 PC 相对 |
| 261 | `R_AARCH64_PREL32` | 32 位 PC 相对（跳转表等） |
| 263–269 | `R_AARCH64_MOVW_UABS_G0…G3`（含 `_NC`） | `movz/movk` 构造绝对地址 |
| 273 | `R_AARCH64_LD_PREL_LO19` | `ldr x0, label` 字面量加载 |
| 274 | `R_AARCH64_ADR_PREL_LO21` | `adr` |
| 275 | `R_AARCH64_ADR_PREL_PG_HI21` | `adrp` |
| 277 | `R_AARCH64_ADD_ABS_LO12_NC` | `add x0, x0, :lo12:sym` |
| 278、284、285、286、299 | `R_AARCH64_LDST8/16/32/64/128_ABS_LO12_NC` | `ldr x0, [x0, :lo12:sym]`（按访问宽度缩放） |
| 279 | `R_AARCH64_TSTBR14` | `tbz/tbnz` |
| 280 | `R_AARCH64_CONDBR19` | `b.cond`、`cbz/cbnz` |
| 282 | `R_AARCH64_JUMP26` | `b` |
| 283 | `R_AARCH64_CALL26` | `bl` |

- 可执行文件：入口符号 `_start`；用户程序基址 `0x400000`（参考链接用 `ld.lld --image-base=0x400000`，one-ld 默认就用这个值）；段按页对齐，OneOS 的 ELF 加载器必须同时接受 4KB 和 64KB 的 `p_align`（ld.lld 在 AArch64 上默认 64KB）。
- 内核和裸机程序用链接脚本链接，脚本只能用 [tool-cli.md](tool-cli.md) 中 one-ld 支持的子集。

## 5. 进程初始栈（Linux 约定，OneOS 与 one-emu 用户态都必须遵守）

进入 `_start` 时，SP 16 字节对齐，指向下面的结构，其余寄存器为 0：

```text
SP → argc
     argv[0] … argv[argc-1], NULL
     envp[0] … envp[n-1], NULL
     auxv: (类型, 值) 对 … (AT_NULL, 0)
     … 参数与环境字符串、AT_RANDOM 的 16 个字节（在更高地址）
```

必须提供的辅助向量：

| 类型 | 编号 | 值 |
|---|---|---|
| `AT_PHDR` / `AT_PHENT` / `AT_PHNUM` | 3 / 4 / 5 | 程序头的地址、大小、个数 |
| `AT_PAGESZ` | 6 | 4096 |
| `AT_ENTRY` | 9 | 程序入口 |
| `AT_UID` / `AT_EUID` / `AT_GID` / `AT_EGID` | 11–14 | 0 |
| `AT_HWCAP` | 16 | FP (1<<0) \| ASIMD (1<<1) \| ATOMICS (1<<8) \| SVE (1<<22) |
| `AT_CLKTCK` | 17 | 100 |
| `AT_SECURE` | 23 | 0 |
| `AT_RANDOM` | 25 | 指向 16 个随机字节 |
| `AT_HWCAP2` | 26 | SVE2 (1<<1) |
| `AT_NULL` | 0 | 结束 |

## 6. 信号帧

信号帧的具体布局由 OneOS 自定（只有 OneOS 和 one-libc 需要理解它），但必须保存并在 `rt_sigreturn`（139）时恢复全部通用寄存器、SP、PC、PSTATE、FP/SIMD 状态（V0–V31、FPCR、FPSR），以及进程使用过 SVE 时的 Z/P/FFR 和向量长度。返回跳板由 one-libc 通过 `SA_RESTORER` 提供。
