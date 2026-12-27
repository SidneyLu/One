# emu-12 标量浮点：FPCR/FPSR、舍入、NaN 规则

> C 模拟器 one-emu · 阶段三：向量、系统服务与网络 · 前置：[emu-07](../emu/emu-07.md)

## 目标

- 实现 fp 标签的全部标量浮点指令
- 精确实现 Arm 的 NaN 传播、默认 NaN、舍入模式、冲刷为零和累积异常标志

## 阅读

- Arm ARM C7（FP 指令）与共享伪代码 `FPAdd`、`FPProcessNaNs`、`FPRound`
- docs/spec/isa-subset.md §4
- What Every Computer Scientist Should Know About Floating-Point Arithmetic（Goldberg）

## 规格与接口

- 结果与 QEMU 逐位一致，包括 FPSR 的累积标志
- 舍入前检测下溢；FZ = 1 时输入的非规格化数置 IDC

## 建议步骤

1. 决定实现路线：照伪代码写一套软件浮点（推荐，结果完全可控），或者用宿主 FPU 并修正 NaN、下溢等差异
2. 先做 FADD/FSUB/FMUL/FDIV/FMADD 的单双精度，再做比较与转换
3. 实现 FPCR 的舍入模式、DN、FZ
4. 跑 `tests/isa/fp`；失败时打印操作数的十六进制和期望结果

## 验收

```sh
make test LAB=emu-12
```

运行以下测试：

- `tests/isa/fp`，开关 `PLATFORM=emu`

## 思考题

- 为什么 FMADD 不能用“先乘再加”两次舍入实现？
- x86 SSE 的默认 NaN 和 Arm 的默认 NaN 分别是什么？

## 笔记

`make note LAB=emu-12` 生成 [notes/emu/emu-12.md](../../../notes/emu/emu-12.md)。
