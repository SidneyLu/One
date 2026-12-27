# rtl-11 MMU：TLB 与硬件页表遍历，在 RTL 上启动 OneOS

> SystemVerilog 处理器 one-cpu · 阶段四：桌面与闭环 · 前置：[rtl-10](../rtl/rtl-10.md)、[emu-09](../emu/emu-09.md)、[os-08](../os/os-08.md)

## 目标

- 实现 TLB 与硬件页表遍历器（4KB、4 级），支持 TTBR0/TTBR1 与 ASID
- 用 one-emu 的设备模型作外设，在 RTL 上启动 OneOS 到 shell

## 阅读

- Arm ARM 中 VMSAv8-64 一章
- Computer Architecture: A Quantitative Approach 第 2.4 节（虚拟内存与 TLB）

## 规格与接口

- 页表遍历通过数据 cache 或直接访问主存均可
- 启动 OneOS 用 `--emu-devices` 或 `--disk`（需要 DIFFTEST=1 构建）

## 建议步骤

1. 实现 TLB 查找与缺失时的页表遍历状态机
2. 实现权限检查与中止异常
3. 实现 TLBI 与 ASID
4. 先跑 MMU 的 ISA 测试，再启动 OneOS；仿真很慢，耐心等待

## 验收

```sh
make test LAB=rtl-11
```

运行以下测试：

- `tests/isa/sys`（筛选 `/(mmu_|at_)`），开关 `PLATFORM=rtl`
- `tests/os/boot`，开关 `PLATFORM=rtl`

## 思考题

- 页表遍历器访问页表时用物理地址还是虚拟地址？
- TLB 缺失的代价有多大？大页能节省多少？

## 笔记

`make note LAB=rtl-11` 生成 [notes/rtl/rtl-11.md](../../../notes/rtl/rtl-11.md)。
