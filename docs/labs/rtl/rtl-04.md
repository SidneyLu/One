# rtl-04 与 one-emu 锁步对拍

> SystemVerilog 处理器 one-cpu · 阶段一：ISA 与工具底座 · 前置：[rtl-03](../rtl/rtl-03.md)、[emu-05](../emu/emu-05.md)

## 目标

- 用 `DIFFTEST=1` 构建测试平台，让 RTL 与 one-emu 的参考实例逐指令比对
- 学会用对拍结果和波形快速定位 RTL 错误

## 阅读

- docs/spec/difftest.md §5
- arch/rtl/sim/difftest.cpp

## 规格与接口

- `one-cpu-sim --difftest` 不一致时退出码为 3，并打印最近 16 条提交

## 建议步骤

1. 确认 libemu 已实现（emu-05）
2. `make -C arch/rtl DIFFTEST=1`，用 `--difftest` 运行 ISA 测试
3. 故意在 ALU 里注入一个错误，观察对拍如何报告
4. 跑 `make test LAB=rtl-04`

## 验收

```sh
make test LAB=rtl-04
```

运行以下测试：

- `tests/rtl`（筛选 `difftest`）

## 思考题

- 只比较“写回的寄存器”和比较“全部寄存器”各有什么优缺点？
- 如果 RTL 一个周期提交两条指令，对拍要怎么处理？

## 笔记

`make note LAB=rtl-04` 生成 [notes/rtl/rtl-04.md](../../../notes/rtl/rtl-04.md)。
