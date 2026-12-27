# emu-01 框架、物理内存、ELF 加载、提交日志

> C 模拟器 one-emu · 阶段一：ISA 与工具底座 · 前置：无

## 目标

- 搭起 one-emu 的骨架：命令行、物理内存、取指-译码-执行循环
- 按 ELF64 程序头把裸机程序装进内存，从入口开始执行
- 实现半主机的 `SYS_WRITE0` 和 `SYS_EXIT`，让程序能输出并以指定退出码结束
- 输出 difftest.md 规定格式的提交日志，作为以后一切调试的基础

## 阅读

- Arm ARM C1（A64 指令集概览）与 C4.1（顶层编码表），只需看懂“按位分组译码”的思路
- ELF for the Arm 64-bit Architecture：ELF 头与程序头（docs/spec/abi.md §4）
- docs/spec/platform.md §3、§7.1，docs/spec/tool-cli.md §9，docs/spec/difftest.md §2
- Arm Semihosting 规范（github.com/ARM-software/abi-aa，semihosting 部分）

## 规格与接口

- 命令行：`one-emu --system X.elf [--semihosting] [--trace-commit F] [--max-insns N]`、`--version`
- 复位状态必须与 QEMU 一致：PSTATE = 0x400003c5、通用寄存器全 0（platform.md §3）
- RAM 从 0x4000_0000 开始，默认 128 MiB；访问 RAM 之外的地址报告错误并停止
- 本实验至少要能执行 `MOVZ`、`ADR`、`HLT #0xF000` 和 `B`（测试程序只用这几条）

## 建议步骤

1. 设计 CPU 状态结构（X0–X30、SP_EL0/SP_EL1、PC、PSTATE）和内存接口（按字节、半字、字、双字读写）
2. 写一个只认识 ELF64 程序头的加载器：遍历 PT_LOAD，按 p_paddr 拷贝 p_filesz 字节、其余清零（这段代码以后可以挪进 tc-01 的 Object 库）
3. 写主循环：取 32 位指令 → 按 Arm ARM C4.1 的 op0 字段分到几大类 → 只实现上面几条指令，遇到未实现的编码就打印 PC 和编码后停止
4. 实现半主机：识别 `HLT #0xF000`，按 W0 分派到 WRITE0/EXIT
5. 实现 `--trace-commit`：每执行一条指令写一行，只列出改变了的寄存器
6. 用 `python3 tools/qemu-trace` 生成同一程序的 QEMU 轨迹，比较两份日志

## 验收

```sh
make test LAB=emu-01
```

运行以下测试：

- `tests/emu/cli`

## 思考题

- 为什么复位时 PSTATE 的 Z 位是 1？这个值是架构规定的还是 QEMU 的实现选择？
- ELF 的 p_vaddr 和 p_paddr 在裸机程序里有什么区别？在 OneOS 内核里呢？
- 提交日志为什么只记“变化”，而不是每条指令都输出全部寄存器？

## 笔记

`make note LAB=emu-01` 生成 [notes/emu/emu-01.md](../../../notes/emu/emu-01.md)。
