# emu-08 平台外设：PL011、GICv2、通用定时器、PSCI

> C 模拟器 one-emu · 阶段二：内核与编译器 · 前置：[emu-07](../emu/emu-07.md)

## 目标

- 实现 platform.md 规定的 PL011、GICv2、通用定时器和 PSCI
- 实现 IRQ 的产生、屏蔽与进入，`WFI` 的等待

## 阅读

- ARM Generic Interrupt Controller Architecture Specification v2（IHI 0048B）第 2–4 章
- Arm ARM D11（The Generic Timer in AArch64 state）
- PL011 Technical Reference Manual（DDI 0183）
- Arm Power State Coordination Interface（DEN 0022）

## 规格与接口

- CNTPCT 默认每条指令加 1（与 QEMU -icount shift=4 一致）
- GICC_IAR 无挂起中断时读出 1023
- UART 的 TX 写到 stdout，RX 从 stdin 非阻塞读取

## 建议步骤

1. 建立 MMIO 分派：按物理地址找到设备，交给设备的读写函数
2. 实现 PL011 的数据和状态寄存器
3. 实现 GICv2 的使能、优先级、目标、挂起和 IAR/EOIR 流程
4. 实现定时器比较与 PPI 30，在每条指令之后检查 IRQ
5. 实现 HVC #0 上的 PSCI SYSTEM_OFF

## 验收

```sh
make test LAB=emu-08
```

运行以下测试：

- `tests/isa/sys`（筛选 `/(timer|gic|uart|psci|wfi|virtio_probe)`），开关 `PLATFORM=emu`

## 思考题

- 电平触发和边沿触发的中断在 GIC 里有什么不同？定时器中断是哪一种？
- 为什么让计数器按指令数推进可以让对拍变得确定？

## 笔记

`make note LAB=emu-08` 生成 [notes/emu/emu-08.md](../../../notes/emu/emu-08.md)。
