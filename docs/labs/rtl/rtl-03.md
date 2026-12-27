# rtl-03 整数 ISA 补全：位掩码译码、移位扩展、位域、条件选择、多周期除法

> SystemVerilog 处理器 one-cpu · 阶段一：ISA 与工具底座 · 前置：[rtl-02](../rtl/rtl-02.md)、[emu-03](../emu/emu-03.md)

## 目标

- 把单周期 CPU 扩展到 `int` 标签的大部分指令
- 用组合逻辑实现 DecodeBitMasks 与通用的位域单元
- 实现多周期除法器和全部寻址方式

## 阅读

- Arm ARM 伪代码 `DecodeBitMasks`、`UBFM`、`ExtendReg`、`ShiftReg`
- Computer Organization and Design ARM Edition 第 3 章（乘除法硬件）

## 规格与接口

- 除法器可以多周期，期间不提交指令
- LSE 原子与独占访问不在本实验要求内（rtl-07 之后可选）

## 建议步骤

1. 实现“移位/扩展操作数”单元，供算术与逻辑指令共用
2. 实现位掩码立即数译码与 UBFM/SBFM/BFM（旋转 + 掩码 + 合并）
3. 实现乘法（可以用 `*`，由综合工具推断）与多周期除法
4. 补齐访存寻址方式、LDP/STP、条件分支类指令

## 验收

```sh
make test LAB=rtl-03
```

运行以下测试：

- `tests/isa/int`（筛选 `/(dp_|br_|ls_(basic|index|regoff|pair|literal))`），开关 `PLATFORM=rtl`

## 思考题

- DecodeBitMasks 在硬件里需要多少级逻辑？能否用查表替代？
- 多周期除法和流水线化除法各有什么取舍？

## 笔记

`make note LAB=rtl-03` 生成 [notes/rtl/rtl-03.md](../../../notes/rtl/rtl-03.md)。
