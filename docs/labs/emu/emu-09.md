# emu-09 MMU：VMSAv8-64 第一阶段地址转换

> C 模拟器 one-emu · 阶段二：内核与编译器 · 前置：[emu-07](../emu/emu-07.md)

## 目标

- 实现 4KB 粒度、48/39 位虚拟地址、TTBR0/TTBR1 的页表遍历
- 实现访问权限、执行权限、访问标志检查和正确的中止异常
- 实现 TLB（可选，但要正确处理 TLBI）和 AT 指令

## 阅读

- Arm ARM 中 “The AArch64 Virtual Memory System Architecture” 一章（转换表格式、TCR、MAIR、错误码）
- Arm Learn the architecture：AArch64 memory management
- docs/spec/isa-subset.md §3 的 MMU 部分

## 规格与接口

- 转换错误、访问标志错误、权限错误的 DFSC/IFSC 要带上级别
- 取指和数据访问使用同一套转换；SCTLR_EL1.M = 0 时恒等映射
- 不实现硬件更新访问标志，AF = 0 的访问产生访问标志错误

## 建议步骤

1. 写一个独立的 `translate(va, access_type, el)` 函数，返回物理地址或错误
2. 按 TCR 的 T0SZ/T1SZ 选择 TTBR 与起始级别，逐级遍历
3. 检查 AP/UXN/PXN/AF，生成正确的 ESR 与 FAR
4. 加 TLB 后，确保 TLBI 和 ASID 的语义正确
5. 跑 `tests/isa/sys` 中的 mmu_ 与 at_ 测试

## 验收

```sh
make test LAB=emu-09
```

运行以下测试：

- `tests/isa/sys`（筛选 `/(mmu_|at_)`），开关 `PLATFORM=emu`

## 思考题

- 48 位 VA、4KB 页需要几级页表？每级索引多少位？
- nG 位和 ASID 解决什么问题？
- TTBR1 的高半区布局为什么适合内核？

## 笔记

`make note LAB=emu-09` 生成 [notes/emu/emu-09.md](../../../notes/emu/emu-09.md)。
