# emu-14 SVE/SVE2：可伸缩向量

> C 模拟器 one-emu · 阶段三：向量、系统服务与网络 · 前置：[emu-13](../emu/emu-13.md)

## 目标

- 实现 sve2 标签的指令：谓词、WHILE 循环、计数、整数与浮点运算、归约、置换、连续/gather/first-fault 访存
- 实现可配置的向量长度（ZCR_EL1.LEN 与 `--sve-vl`），以及 SVE 访问陷入
- 做向量长度扩展实验：同一个向量化程序在 128 到 2048 位下的指令数变化

## 阅读

- Arm ARM 中 SVE 指令部分
- Arm Learn the architecture：Introduction to SVE / SVE2
- A64 SVE 编程指南（Arm），ACLE for SVE（arm_sve.h）

## 规格与接口

- 谓词标志：N = 第一个活动元素为真，Z = 没有活动元素为真，C = 最后一个活动元素不为真
- Zn 的低 128 位就是 Vn；VL 改变时 Z/P 的高位清零
- `tests/isa/sve2` 在 VL = 256 下运行，`tests/isa/sve2-vla` 中的程序与 VL 无关，在 128、512、2048 位下各跑一次

## 建议步骤

1. 把 Z 寄存器扩到 2048 位、P 寄存器扩到 256 位，所有向量操作都按当前 VL 循环
2. 先做谓词与 WHILE、PTEST 和标志，再做整数运算
3. 做连续加载存储，再做 gather/scatter 与 first-fault（FFR）
4. 补齐 SVE2 新增指令与浮点
5. 用 `--perf` 比较 sve2-vla 程序在不同 VL 下的指令数

## 验收

```sh
make test LAB=emu-14
```

运行以下测试：

- `tests/isa/sve2`，开关 `PLATFORM=emu`
- `tests/isa/sve2-vla`，开关 `PLATFORM=emu` `SVE_VL=2048`

## 思考题

- 为什么 SVE 的循环不需要“尾部处理”？
- first-fault 加载解决了什么问题（想想 strlen）？
- VL 翻倍时，sve2-vla 程序的指令数是否正好减半？为什么？

## 笔记

`make note LAB=emu-14` 生成 [notes/emu/emu-14.md](../../../notes/emu/emu-14.md)。
