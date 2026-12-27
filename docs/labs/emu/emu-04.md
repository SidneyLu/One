# emu-04 半主机、签名测试、调试器、itrace/ftrace、QEMU 轨迹对拍

> C 模拟器 one-emu · 阶段一：ISA 与工具底座 · 前置：[emu-03](../emu/emu-03.md)

## 目标

- 完善半主机（WRITEC、EXIT_EXTENDED）和测试支持
- 做一个简单的单步调试器：单步、查看寄存器和内存、断点、监视点
- 实现指令轨迹（itrace，带反汇编）和函数调用轨迹（ftrace，用 ELF 符号表）
- 让 one-emu 的提交日志与 QEMU 在一组程序上逐条一致

## 阅读

- docs/spec/difftest.md §2、§3
- tools/qemu-trace 的源码
- NJU ICS PA 讲义中“基础设施”一节（sdb、itrace、ftrace 的思路）

## 规格与接口

- `--trace-commit` 的格式严格遵守 difftest.md §2；以 `#` 开头的行是注释
- 调试器、itrace、ftrace 的命令行由你设计（建议 `--debug`、`--itrace`、`--ftrace`）

## 建议步骤

1. 补全半主机操作
2. 实现调试器的命令循环：`si [N]`、`info r`、`x ADDR N`、`b ADDR`、`w ADDR`
3. 反汇编可以先只打印编码，tc-01 完成后改用 one-objdump 的反汇编库
4. 解析 ELF 符号表，在 BL/RET 时打印调用和返回
5. 跑 `make test LAB=emu-04`，它会用 qemu-trace 比较每个程序的完整轨迹

## 验收

```sh
make test LAB=emu-04
```

运行以下测试：

- `tests/emu/trace`

## 思考题

- QEMU 的 `-d cpu` 日志记录的是每条指令执行前还是执行后的状态？qemu-trace 是怎么处理的？
- ftrace 如何区分尾调用（`b func`）和普通跳转？

## 笔记

`make note LAB=emu-04` 生成 [notes/emu/emu-04.md](../../../notes/emu/emu-04.md)。
