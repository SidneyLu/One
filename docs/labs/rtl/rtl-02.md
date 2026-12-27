# rtl-02 单周期 mini-A64 CPU

> SystemVerilog 处理器 one-cpu · 阶段一：ISA 与工具底座 · 前置：[rtl-01](../rtl/rtl-01.md)、[emu-02](../emu/emu-02.md)

## 目标

- 实现能执行 isa-subset.md `mini` 全部指令的单周期 CPU
- 通过 DPI 访问内存、调用半主机，并在每条指令提交时调用 `one_commit`

## 阅读

- Computer Organization and Design ARM Edition 第 4.1–4.4 节（LEGv8 单周期数据通路）
- Arm ARM C4.1（顶层编码）
- docs/spec/rtl-interface.md §2、§3

## 规格与接口

- 指令和数据都通过 `one_pmem_read/one_pmem_write` 访问（组合读即可）
- `HLT #0xF000` 时调用 `one_semihost(X0, X1)` 并把返回值写回 X0
- 登记通用寄存器堆（`one_set_gpr_ptr`），提交日志和对拍都要用它

## 建议步骤

1. 画出数据通路：PC → 取指 → 译码 → 寄存器堆 → ALU → 访存 → 写回
2. 按 mini 指令列出控制信号表，写译码器
3. 实现寄存器堆（注意寄存器 31 在 ADD 立即数里是 SP、在其他地方是 XZR）
4. 接上 DPI 内存与半主机
5. 跑 `make test LAB=rtl-02`

## 验收

```sh
make test LAB=rtl-02
```

运行以下测试：

- `tests/isa/mini`，开关 `PLATFORM=rtl`

## 思考题

- 单周期 CPU 的时钟周期由哪条指令决定？
- 为什么把 SP 和 XZR 都编码为 31 在硬件上是可行的？

## 笔记

`make note LAB=rtl-02` 生成 [notes/rtl/rtl-02.md](../../../notes/rtl/rtl-02.md)。
