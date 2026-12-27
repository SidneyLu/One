# rtl-06 分支预测：BTB、gshare、返回地址栈

> SystemVerilog 处理器 one-cpu · 阶段二：内核与编译器 · 前置：[rtl-05](../rtl/rtl-05.md)

## 目标

- 在取指阶段加入 BTB、gshare 方向预测器和返回地址栈
- 与 emu-11 的预测器模型比较命中率，理解时序更新带来的差异

## 阅读

- Computer Architecture: A Quantitative Approach 第 3.3 节
- McFarling, Combining Branch Predictors（gshare）

## 规格与接口

- 预测错误必须在决断阶段恢复，对拍保持通过
- 建议用 `$display` 或额外的 DPI 调用输出预测统计，与 one-emu 的 `--perf` 对比

## 建议步骤

1. 实现 BTB（直接映射即可）与预测下一 PC
2. 实现 gshare 与全局历史寄存器的推测更新与恢复
3. 实现返回地址栈（BL 压栈、RET 弹栈）
4. 用 tests/bench 中的程序比较预测前后的 IPC

## 验收

```sh
make test LAB=rtl-06
```

运行以下测试：

- `tests/isa/int`（筛选 `/br_`），开关 `PLATFORM=rtl`

预测器的质量没有自动验收；请记录 IPC 和命中率，与 emu-11 的模型对比，写进笔记。

## 思考题

- 为什么 RTL 的命中率通常低于“理想更新”的模型？
- 返回地址栈在递归很深时会怎样？

## 笔记

`make note LAB=rtl-06` 生成 [notes/rtl/rtl-06.md](../../../notes/rtl/rtl-06.md)。
