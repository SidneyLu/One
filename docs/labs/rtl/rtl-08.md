# rtl-08 异常、系统寄存器、定时器中断、精确异常

> SystemVerilog 处理器 one-cpu · 阶段二：内核与编译器 · 前置：[rtl-07](../rtl/rtl-07.md)、[emu-07](../emu/emu-07.md)

## 目标

- 实现 EL0/EL1、异常进入与 ERET、主要系统寄存器
- 在流水线中实现精确异常
- 实现通用定时器和 IRQ（中断控制器由测试平台用 one-emu 的设备模型提供）

## 阅读

- Arm ARM D1
- Computer Architecture: A Quantitative Approach 附录 C.4（精确异常）

## 规格与接口

- 定时器 PPI 通过 `one_ppi_level` 送给测试平台；IRQ 线通过 `one_irq_pending` 读回
- 进入 IRQ 异常的那条提交带 IRQ 标志（difftest.md §5）

## 建议步骤

1. 加入系统寄存器堆与 MRS/MSR
2. 实现同步异常：在 WB 阶段统一处理，冲刷后续指令
3. 实现 IRQ：在指令边界采样 `one_irq_pending`
4. 实现定时器比较逻辑

## 验收

```sh
make test LAB=rtl-08
```

运行以下测试：

- `tests/isa/sys`（筛选 `/(exc_|el0_|sysreg|daif)`），开关 `PLATFORM=rtl`

## 思考题

- 为什么异常最好在流水线的最后一级统一处理？
- ERET 之后流水线里已经取进来的指令怎么办？

## 笔记

`make note LAB=rtl-08` 生成 [notes/rtl/rtl-08.md](../../../notes/rtl/rtl-08.md)。
