# emu-02 整数 I：译码、数据处理、位掩码立即数、分支

> C 模拟器 one-emu · 阶段一：ISA 与工具底座 · 前置：[emu-01](../emu/emu-01.md)

## 目标

- 实现 isa-subset.md 中 `mini` 和 `int` 的全部数据处理与分支指令
- 正确实现 NZCV 的计算，包括加法、减法、带进位运算的 C 和 V
- 实现位掩码立即数（DecodeBitMasks）和位域指令 UBFM/SBFM/BFM 及其全部别名

## 阅读

- Arm ARM C4.1.2–C4.1.5（数据处理指令编码），C6.2 中对应指令的伪代码
- Arm ARM 共享伪代码：`AddWithCarry`、`DecodeBitMasks`、`ConditionHolds`
- Computer Organization and Design ARM Edition（LEGv8）第 2 章

## 规格与接口

- 32 位形式写 W 寄存器时高 32 位清零；寄存器 31 在不同指令里是 SP 还是 XZR，要逐条按编码表判断
- `UDIV/SDIV` 除以 0 得 0，`INT_MIN / -1 = INT_MIN`
- 测试是自检的：输出 PASS、退出码 0；失败时输出用例名，退出码是用例序号（difftest.md §1）

## 建议步骤

1. 先实现 mini 的约 20 条指令，跑通 `tests/isa/mini`
2. 用伪代码 `AddWithCarry` 统一实现 ADD/SUB/ADC/SBC/CMP/CMN 的结果与标志
3. 照伪代码实现 `DecodeBitMasks`，再用它实现逻辑立即数和位域指令
4. 实现条件码判断，然后是 B.cond、CSEL 家族、CCMP/CCMN
5. 实现移位/扩展寄存器操作数的通用函数，供 ADD/SUB/逻辑运算共用
6. 失败时用 `tools/qemu-trace` 找到第一条出错的指令

## 验收

```sh
make test LAB=emu-02
```

运行以下测试：

- `tests/isa/mini`，开关 `PLATFORM=emu`
- `tests/isa/int`（筛选 `/(dp_|br_)`），开关 `PLATFORM=emu`

## 思考题

- `DecodeBitMasks` 能编码哪些 64 位常量？为什么 0 和全 1 不能编码？
- 为什么 A64 没有单独的 MOV 和 LSL 指令编码？列举五个“别名”及其真实指令。
- SUBS 的 C 标志表示“没有借位”。用 AddWithCarry 推导一遍。

## 笔记

`make note LAB=emu-02` 生成 [notes/emu/emu-02.md](../../../notes/emu/emu-02.md)。
