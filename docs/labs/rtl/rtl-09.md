# rtl-09 NEON 整数子集

> SystemVerilog 处理器 one-cpu · 阶段三：向量、系统服务与网络 · 前置：[rtl-08](../rtl/rtl-08.md)、[emu-13](../emu/emu-13.md)

## 目标

- 加入 128 位 V 寄存器堆和按车道并行的整数 SIMD 单元
- 实现 neon-int 中的算术、比较、移位、宽窄、置换、归约与 LD1/ST1

## 阅读

- Arm ARM C7 中 Advanced SIMD 整数指令
- Arm Learn the architecture：Neon programmer's guide

## 规格与接口

- 登记向量寄存器堆（`one_set_vreg_ptr`）以便对拍
- 浮点 SIMD 不在要求内

## 建议步骤

1. 实现 V 寄存器堆（两个读口、一个写口起步）
2. 实现按元素大小切分的车道 ALU
3. 实现归约树与置换网络
4. 实现 128 位访存

## 验收

```sh
make test LAB=rtl-09
```

运行以下测试：

- `tests/isa/neon`（筛选 `/neon_(int|widen|sat|perm|reduce|ldst|dup)`），开关 `PLATFORM=rtl`

## 思考题

- 车道 ALU 如何复用同一套加法器支持 8/16/32/64 位元素？
- ADDV 的归约树需要几级？

## 笔记

`make note LAB=rtl-09` 生成 [notes/rtl/rtl-09.md](../../../notes/rtl/rtl-09.md)。
