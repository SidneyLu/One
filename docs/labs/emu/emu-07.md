# emu-07 异常级与系统寄存器

> C 模拟器 one-emu · 阶段二：内核与编译器 · 前置：[emu-04](../emu/emu-04.md)

## 目标

- 实现 EL0/EL1 两个异常级、异常进入与返回（向量表、ELR/SPSR/ESR/FAR）
- 实现 sys 标签中的系统寄存器和 PSTATE 访问指令
- 实现 CPACR_EL1 控制的 FP/SVE 陷入

## 阅读

- Arm ARM D1（AArch64 系统级程序员模型）：异常进入、返回、ESR 编码
- Arm Learn the architecture：AArch64 Exception Model
- docs/spec/isa-subset.md §3

## 规格与接口

- 向量表偏移：当前 EL 用 SP_EL0 / SP_ELx / 低 EL AArch64，组内同步/IRQ/FIQ/SError
- ESR_EL1 的 EC/IL/ISS 只要求测试会检查的字段正确（见 isa-subset.md §3）
- MSR/MRS 访问未实现的系统寄存器产生未定义指令异常

## 建议步骤

1. 把“当前 EL 与 SP 选择”纳入 CPU 状态，实现 SP 的分组
2. 实现 SVC/BRK/ERET 与未定义指令的异常进入
3. 实现系统寄存器表（建议用编码 op0:op1:CRn:CRm:op2 做键）
4. 实现 CPACR 陷入；跑 `tests/isa/sys` 中异常相关的测试

## 验收

```sh
make test LAB=emu-07
```

运行以下测试：

- `tests/isa/sys`（筛选 `/(exc_|el0_|sysreg|daif|cpacr)`），开关 `PLATFORM=emu`

## 思考题

- 为什么异常进入时要把 PSTATE 保存到 SPSR，而不是让软件自己保存？
- 从 EL1 `eret` 到 EL0 时，SP 会切换到哪一个？

## 笔记

`make note LAB=emu-07` 生成 [notes/emu/emu-07.md](../../../notes/emu/emu-07.md)。
