# emu-13 NEON（Advanced SIMD）

> C 模拟器 one-emu · 阶段三：向量、系统服务与网络 · 前置：[emu-12](../emu/emu-12.md)

## 目标

- 实现 neon 标签的整数与浮点 SIMD 指令
- 实现 V 寄存器的各种排列与标量视图，结构化加载存储与置换

## 阅读

- Arm ARM C7（Advanced SIMD 指令）
- Arm Learn the architecture：Neon programmer's guide

## 规格与接口

- 写 Vn 时 Zn 的高位清零（为 emu-14 做准备）
- 饱和运算设置 FPSR.QC

## 建议步骤

1. 把 V 寄存器做成 128 位字节数组，写好“按元素大小读写第 i 个元素”的工具函数
2. 按类别实现：整数算术 → 比较与逻辑 → 移位与宽窄转换 → 饱和 → 置换 → 归约 → 浮点
3. 实现 LD1–LD4/ST1–ST4 与后变址
4. 跑 `tests/isa/neon`

## 验收

```sh
make test LAB=emu-13
```

运行以下测试：

- `tests/isa/neon`，开关 `PLATFORM=emu`

## 思考题

- LD3 把内存中的 RGBRGB… 拆到三个寄存器，元素顺序是怎样的？
- UZP1/ZIP1 能组合出哪些常见的数据重排？

## 笔记

`make note LAB=emu-13` 生成 [notes/emu/emu-13.md](../../../notes/emu/emu-13.md)。
