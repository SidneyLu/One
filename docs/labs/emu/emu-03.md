# emu-03 整数 II：访存、LDP/STP、独占与 LSE 原子、乘除

> C 模拟器 one-emu · 阶段一：ISA 与工具底座 · 前置：[emu-02](../emu/emu-02.md)

## 目标

- 实现全部整数访存指令与寻址方式（无符号偏移、非缩放、前/后变址、寄存器偏移、字面量）
- 实现 LDP/STP、符号扩展加载、独占访问和 LSE 原子操作
- 实现乘法、乘加和除法指令

## 阅读

- Arm ARM C4.1.4（Loads and Stores 编码），C6.2 中 LDR/STR/LDP/LDXR/LDADD/CAS 等指令
- Arm ARM B2（内存模型）中关于独占监视器的部分

## 规格与接口

- 写回形式（前/后变址）中基址寄存器与目的寄存器相同时的行为，按 Arm ARM 的 CONSTRAINED UNPREDICTABLE 规则选择与 QEMU 一致的处理
- 单核下独占监视器只需记录最近一次 LDXR 的地址与大小；STXR 成功返回 0
- 非对齐访问：SCTLR_EL1.A = 0 时普通访存允许非对齐，独占和原子访问非对齐时产生对齐错误（emu-07 之后才需要报异常）

## 建议步骤

1. 先实现一个通用的“计算有效地址”函数，覆盖所有寻址方式
2. 实现各宽度的加载/存储与符号扩展
3. 实现 LDP/STP（注意 LDPSW）
4. 实现 LDXR/STXR/LDAXR/STLXR/LDAR/STLR/CLREX，再实现 LSE 的 LDADD 家族、SWP、CAS
5. 实现 MADD/MSUB/SMULH/UMULH/SMADDL/UMADDL 和 UDIV/SDIV

## 验收

```sh
make test LAB=emu-03
```

运行以下测试：

- `tests/isa/int`（筛选 `/ls_`），开关 `PLATFORM=emu`

## 思考题

- `ldr x0, [x1, w2, sxtw #3]` 的有效地址怎么算？
- 为什么 Armv8.1 要引入 LSE 原子指令？它和 LDXR/STXR 循环相比在多核上有什么好处？
- SMULH 的结果怎么在 C 里不借助 128 位整数算出来？

## 笔记

`make note LAB=emu-03` 生成 [notes/emu/emu-03.md](../../../notes/emu/emu-03.md)。
