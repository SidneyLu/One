# rtl-01 Verilator 流程、波形与 ALU 随机测试

> SystemVerilog 处理器 one-cpu · 阶段一：ISA 与工具底座 · 前置：无

## 目标

- 熟悉 Verilator 的工作方式：SystemVerilog 编译成 C++ 模型，由 C++ 测试平台驱动
- 写出 one-cpu 的第一个模块（64 位 ALU），用随机测试对照 C 参考模型验证
- 学会生成和查看 FST 波形

## 阅读

- Verilator 手册：Overview、Connecting to C++、DPI
- docs/spec/rtl-interface.md 与 arch/rtl/README.md
- Digital Design and Computer Architecture: ARM Edition 第 4、5 章（SystemVerilog 与运算部件）

## 规格与接口

- 顶层模块 `one_cpu_top #(VLEN)(clk, rst_n)` 的端口不能改
- 删除占位模块中的 `one_unimplemented()` 调用后，`one-cpu-sim --probe` 必须返回 0
- `make -C arch/rtl lint` 不能有错误

## 建议步骤

1. 读 arch/rtl/sim/main.cpp，弄清时钟、复位和 DPI 调用的时序
2. 写 ALU 模块（加、减、与、或、异或、移位，输出 NZCV）
3. 在 `arch/rtl/` 下另建一个小测试平台（或用 Verilator 的 `--binary`）对 ALU 做随机测试，参考值用 C 计算
4. 把顶层改成一个只实例化 ALU、在复位后什么也不做的空壳，跑通 probe
5. 用 `TRACE=1` 生成波形并用 GTKWave 查看

## 验收

```sh
make test LAB=rtl-01
```

运行以下测试：

- `tests/rtl`（筛选 `probe`）

## 思考题

- Verilator 是周期仿真器，它不支持 `#10` 这样的延迟。这对写测试平台有什么影响？
- 为什么 ALU 的 V 标志不能简单用“结果符号位变化”判断？

## 笔记

`make note LAB=rtl-01` 生成 [notes/rtl/rtl-01.md](../../../notes/rtl/rtl-01.md)。
