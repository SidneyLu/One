# emu-17 执行加速：译码缓存与基本块链接

> C 模拟器 one-emu · 阶段四：桌面与闭环 · 前置：[emu-14](../emu/emu-14.md)

## 目标

- 把 one-emu 的速度提高到足以流畅运行桌面（目标：CPU 密集程序每秒上亿条指令）
- 实现译码缓存、基本块缓存与块间链接，并正确处理自修改代码和页表变化

## 阅读

- QEMU TCG 的设计（翻译块、链接、失效）
- Efficient interpretation using quickening（论文）
- Computer Architecture: A Quantitative Approach 附录中关于性能测量的部分

## 规格与接口

- `--perf` 输出 `perf.mips`
- 加速后全部 ISA 测试仍然通过；写代码页或执行 IC IALLU / TLBI 时必须使缓存失效

## 建议步骤

1. 测量：用 `perf` 工具找出热点（通常是译码和内存访问）
2. 缓存每个 PC 的译码结果，再把连续指令组成基本块
3. 加快内存访问：为 MMU 加软件 TLB
4. 实现块链接与失效
5. 跑速度测试与回归测试

## 验收

```sh
make test LAB=emu-17
```

运行以下测试：

- `tests/emu/perf`（筛选 `speed`）
- `tests/isa/int`，开关 `PLATFORM=emu`

## 思考题

- 为什么基本块链接能显著提速？什么情况下必须断开链接？
- 动态二进制翻译（JIT）比解释执行快在哪里？代价是什么？

## 笔记

`make note LAB=emu-17` 生成 [notes/emu/emu-17.md](../../../notes/emu/emu-17.md)。
