# rtl-10 SVE2 整数子集：谓词寄存器与谓词化访存

> SystemVerilog 处理器 one-cpu · 阶段三：向量、系统服务与网络 · 前置：[rtl-09](../rtl/rtl-09.md)、[emu-14](../emu/emu-14.md)

## 目标

- 加入 Z 寄存器（VLEN 位）和 P 寄存器，实现谓词化的整数运算
- 实现 WHILE、PTEST 与标志、INC/CNT、谓词化连续加载存储和部分 SVE2 指令

## 阅读

- Arm ARM 中 SVE 整数指令与谓词指令
- Introduction to SVE2（Arm）

## 规格与接口

- 用 `make -C arch/rtl VLEN=256` 构建；`tests/isa/sve2` 在 VL = 256 下运行
- 登记谓词寄存器堆（`one_set_preg_ptr`）

## 建议步骤

1. 把 V 寄存器堆扩成 Z 寄存器堆（低 128 位共享）
2. 实现 P 寄存器堆与谓词运算
3. 让车道 ALU 带上谓词（合并/清零）
4. 实现带字节使能的谓词化访存
5. 实现 WHILELO 与 PTEST 标志

## 验收

```sh
make test LAB=rtl-10
```

运行以下测试：

- `tests/isa/sve2`（筛选 `/(sve_(pred|while|count|int|reduce|perm|ldst|ffr)|sve2_int)`），开关 `PLATFORM=rtl`

## 思考题

- 谓词化访存在 cache 行边界上要注意什么？
- VLEN 参数化让哪些部分的面积随之线性增长？

## 笔记

`make note LAB=rtl-10` 生成 [notes/rtl/rtl-10.md](../../../notes/rtl/rtl-10.md)。
