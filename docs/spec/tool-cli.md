# 工具命令行

所有 `one-*` 工具的命令行都是对应 LLVM 工具的**兼容子集**：测试在 RUN 行里写 `%mc`、`%ld` 这样的占位符，替换开关决定它展开成 LLVM 的工具还是你的工具，所以两者必须接受同样的选项、给出同样语义的结果。

## 0. 通用约定

- `--version`：打印 `工具名 version 文字` 并以 0 退出。测试运行器用它判断工具是否已实现：占位程序输出 `ONE_UNIMPLEMENTED` 并以 **99** 退出，对应测试记为“待完成”。
- 诊断写到 stderr，格式为 `文件:行:列: error: 消息`（还有 `warning:`、`note:`）；出错时退出码为 1。
- `-o 文件` 指定输出，`-o -` 表示 stdout。

## 1. one-cc（对应 clang）

| 模式 | 选项 | 实验 |
|---|---|---|
| 预处理 | `-E [-P]` | tc-07 |
| 只做语法与语义检查 | `-fsyntax-only` | tc-07、tc-08 |
| 生成 IR | `-S -emit-llvm` | tc-08 |
| 生成汇编 / 目标文件 / 可执行文件 | `-S` / `-c` / 无模式选项 | tc-14（驱动） |

必须接受：`--target=aarch64-linux-gnu|aarch64-none-elf`、`-O0 -O1 -O2 -O3 -Os`、`-I 目录`、`-isystem 目录`、`-D 名[=值]`、`-U 名`、`-nostdinc`、`-ffreestanding`、`-fno-builtin`、`-march=armv9-a[+扩展]`、`-mgeneral-regs-only`、`-std=c11`、`-w`、`-g0`。以下选项必须接受但可以没有效果：`-fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-outline-atomics -Xclang -disable-O0-optnone -Wall`。链接可执行文件时默认链接 `build/libc/crt1.o` 和 `libc.a`（`-nostdlib` 关闭）。

## 2. one-opt（对应 opt）

`one-opt [-S] [-passes=流水线] [-disable-output] 输入.ll -o 输出.ll`

- 流水线是逗号分隔的 pass 名（新 Pass Manager 的文本语法），至少支持 `verify mem2reg sccp adce dce gvn licm simplifycfg instcombine inline`，适配器写法 `loop-mssa(licm)`（LLVM 要求 LICM 这样写，测试照此书写；你可以把它当作 `licm`），以及别名 `default<O0>` 到 `default<O3>`（展开成你自己的流水线）。
- 总是输出文本 IR（`-S` 可省略）。

## 3. one-llc（对应 llc）

`one-llc [-O0|-O1|-O2|-O3] [-mtriple=…] [-mattr=…] [-relocation-model=static] [-filetype=asm|obj] 输入.ll -o 输出`

`-mattr` 决定可用的指令（见 isa-subset.md §7）：不含 `+fp-armv8` 时不能使用任何 FP/SIMD 寄存器。

## 4. one-lli（对应 lli）

`one-lli [-force-interpreter] 输入.ll [程序参数…]`：退出码为 `main` 的返回值，外部函数范围见 llvm-ir-subset.md §6。

## 5. one-mc（对应 llvm-mc，兼作汇编器）

`one-mc [-triple=…] [-mattr=…] [-filetype=asm|obj] [-show-encoding] [-o 输出] 输入.s`

- `-show-encoding`（与 `-filetype=asm` 一起用）：每条指令后面跟 `// encoding: [0x20,0x10,0x00,0x91]`（小端字节，小写十六进制，与 llvm-mc 相同）。测试只检查编码，不检查打印出的汇编文本。
- `-filetype=obj`：输出符合 abi.md §4 的 ELF64 可重定位文件。`-mattr` 可以忽略（接受全部子集指令）。
- 汇编语法（GNU 风格，即 llc 和 one-llc 的输出）：
  - 伪指令：`.text .data .bss .section 名[,"标志"[,@类型]] .globl/.global .local .weak .type 符号,@function|@object .size 符号,表达式 .p2align n[,填充] .balign n .align n .byte .hword/.short/.2byte .word/.long/.4byte .xword/.quad/.8byte .ascii .asciz/.string .zero/.skip n[,填充] .set/.equ 符号,表达式 .inst 值`；`.file .ident .addrsig .addrsig_sym` 接受并忽略。
  - 表达式：符号、数字（十进制/十六进制/二进制/字符）、`+ - * / % << >> & | ^ ~`、括号、当前位置 `.`；重定位修饰 `:lo12: :abs_g0: :abs_g0_nc: :abs_g1: :abs_g1_nc: :abs_g2: :abs_g2_nc: :abs_g3:`；立即数前缀 `#`。
  - 标号：普通符号、`.L` 开头的局部标号（不进符号表）、数字局部标号 `1:` 与 `1b/1f`。
  - PC 相对指令的目标可以写标号，也可以写 `#偏移`：`b bl b.cond cbz cbnz tbz tbnz adr` 与字面量 `ldr` 的偏移是相对本条指令地址的字节数（`b #-128`、`adr x0, #568313`），`adrp` 的偏移是 4096 的整数倍（`adrp x1, #145326080`）。这与 llvm-mc 的写法相同，tests/mc 用它覆盖编码的全部范围。
  - tc-12 增加：`ldr x0, =值` 伪指令与字面量池（`.ltorg` 或节末尾）。

## 6. one-objdump 与 one-readelf（对应 llvm-objdump、llvm-readelf）

- `one-objdump -d [--no-show-raw-insn] [--no-leading-addr] [--mattr=特性]`：反汇编可执行节，指令文本（助记符、别名、操作数写法）与 llvm-objdump 相同。`--mattr` 与 llvm-objdump 一样决定可以解码哪些扩展（测试对 SVE2 写 `--mattr=+v9a,+sve2`）；你可以忽略它、总是解码全部扩展。分支、`adr`、`adrp`、字面量 `ldr` 等 PC 相对指令显示为算好的目标地址，后跟 `<符号+偏移>` 注释（如 `b 0x8 <.text+0x8>`、`bl 0x400120 <greet>`），与 llvm-objdump 相同；可重定位文件里地址从节的开头 0 算起。另支持 `-h`（节头）、`-t`（符号表）、`-r`（重定位）。
- `one-readelf -h -S -s -r -l`：GNU readelf 风格输出（与 llvm-readelf 相同）。测试用 FileCheck 检查关键字段，对空白不敏感。

## 7. one-ld（对应 ld.lld）与 one-ar（对应 llvm-ar）

`one-ld [-static] [-e 入口] [--image-base=地址] [-T 脚本] [-r] [-z max-page-size=N] [-o 输出] 输入（.o/.a）…`

- 默认入口 `_start`、默认基址 `0x400000`、默认页大小 4096。
- 按 lld 的规则从静态库中抽取成员，直到没有新的未定义符号。
- 错误：`error: undefined symbol: 名字`、`error: duplicate symbol: 名字`，退出码 1。
- `-r`：输出可重定位文件（用于合并 crt1.o）。
- 链接脚本子集：`ENTRY(符号)`、`SECTIONS { … }`、`. = 表达式;`、`符号 = 表达式;`、`PROVIDE(符号 = 表达式);`、输出节 `名 [地址] : [AT(加载地址)] { 输入模式 }`、输入模式 `*(.text .text.*)` 与 `KEEP(…)`、`ALIGN(n)`、`ADDR(节)`、`SIZEOF(节)`、`/DISCARD/ : { … }`。

`one-ar rcs 库.a 目标文件…`（创建或替换并写符号索引）、`one-ar t 库.a`（列出）、`one-ar x 库.a`（解包）；格式为 GNU/SysV `!<arch>`，含 `/` 符号表和 `//` 长文件名表。

## 8. one-tblgen（对应 llvm-tblgen）

`one-tblgen --print-records [-I 目录] 输入.td [-o 输出]`：用 llvm-tblgen 的格式打印所有类和记录。tc-02 的测试比较两者对同一个 `.td` 的输出。要求支持的 TableGen 子集：`class`（含模板参数）、`def`、`let`（记录内与外层 `let … in`）、`multiclass`/`defm`、`foreach`、`include`；类型 `bit bits<n> int string list<T> dag` 与类类型；值：整数、字符串、`?`、`{a, b}` 位串、列表、位切片 `x{7-0}`、`!add !sub !mul !shl !srl !and !or !xor !not !eq !ne !lt !gt !if !cond !strconcat !size !head !tail !listconcat !cast`。后端选项（例如 `-gen-a64-encoder`）由你自己设计，不在测试范围内。

## 9. one-emu

```text
one-emu --system 内核或测试.elf [--mem 128M] [--semihosting] [--sve-vl 256] [--disk 镜像]
        [--net user[,hostfwd=tcp::主机端口-:客户端口]…|socket,udp=地址:端口,local=地址:端口[,mac=…][,if=n]|off]
        [--gui|--headless] [--qmp unix:路径|tcp:端口] [--gdb tcp:端口] [--pcap 文件]
        [--trace-commit 文件] [--max-insns N] [--realtime] [--perf]
        [--cache l1d=大小:路数:行字节] [--bp 名字[:参数]]
one-emu --user 程序.elf [程序参数…] [--sve-vl N] [--trace-commit 文件] [--max-insns N]
```

- 退出码：半主机 `SYS_EXIT` 的退出码；PSCI SYSTEM_OFF 为 0；用户态为程序的退出码（被信号杀死为 128 + 信号号）；超过 `--max-insns` 为 124；模拟器内部错误为 1。
- 半主机输出与 UART 输出都写 stdout，诊断写 stderr。
- `--trace-commit` 的格式见 difftest.md §2；`--qmp` 的协议见 qmp.md；`--gdb` 实现 GDB 远程协议（emu-05）。
- `--perf` 在结束时向 stderr 打印 `perf.<名字> <数值>`，至少包括 `insns`、`l1d.access`、`l1d.miss`、`bp.branch`、`bp.mispred`、`cycles`，以及 `mips`（emu-16）。`l1d` 只统计已执行的加载/存储指令（不含取指，也不含半主机实现自己读内存）；`bp.branch` 只统计条件分支（`b.cond`、`cbz`/`cbnz`、`tbz`/`tbnz`）。`--cache l1d=32k:8:64` 是 32KB、8 路、64 字节行；工作集装得下时不得发生容量缺失或冲突缺失。`--bp gshare:12` 是 12 位全局历史的 gshare。`tests/emu/perf` 里的期望值按这个口径手算。

## 10. one-cpu-sim（Verilator 测试平台，已提供）

`one-cpu-sim 镜像.bin [--base 地址] [--entry 地址] [--mem MB] [--max-cycles N] [--watchdog N] [--difftest] [--emu-devices] [--disk 镜像] [--wave 文件.fst] [--trace-commit 文件] [--perf] [--probe] [--version]`

- 镜像是平坦二进制（`llvm-objcopy -O binary` 从 ELF 得到），装在 `--base`（默认 `0x4008_0000`），从 `--entry`（默认等于 base）开始执行。
- `--difftest`：与 one-emu 的参考实例锁步对拍；`--emu-devices`（`--disk` 隐含它）：外设由 one-emu 的设备模型提供，否则只有一个最简单的 UART（写 `DR` 输出字符）。这两项都需要 `make -C arch/rtl DIFFTEST=1`。
- `--trace-commit`：输出与 one-emu 相同格式的提交日志（一个周期提交多条指令时，寄存器变化记在该周期最后一条上）。
- `--watchdog N`：连续 N 个周期（默认 100 万）没有提交指令就报错退出。
- 退出码：半主机退出码；超时或看门狗 124；对拍不一致 3；RTL 仍是占位模块时 99。`--probe` 只做复位，用来判断 RTL 是否已实现。

## 11. mkfs

`mkfs -o fs.img --size 64M 根目录`：把目录树打包成 OneOS 文件系统镜像；必须支持 `--version`（`make image` 用它判断 mkfs 是否已实现）。
