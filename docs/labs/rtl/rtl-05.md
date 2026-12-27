# rtl-05 五级流水线：前递、冒险与冲刷

> SystemVerilog 处理器 one-cpu · 阶段二：内核与编译器 · 前置：[rtl-04](../rtl/rtl-04.md)

## 目标

- 把单周期 CPU 改造成 IF/ID/EX/MEM/WB 五级流水线
- 实现数据前递、load-use 停顿、分支冲刷，正确处理 NZCV 相关
- 用周期计数和提交计数计算 CPI

## 阅读

- Computer Organization and Design ARM Edition 第 4.5–4.9 节
- Computer Architecture: A Quantitative Approach 附录 C

## 规格与接口

- 一个周期最多提交一条指令
- 对拍必须全程通过；`--perf` 打印 IPC

## 建议步骤

1. 加入流水线寄存器，先不处理冒险，只跑无相关的程序
2. 加入前递网络与冒险检测单元
3. 实现分支在 EX 阶段决断与错误路径冲刷
4. 处理 NZCV 前递与多周期除法的停顿
5. 用对拍跑完 `tests/isa/int`

## 验收

```sh
make test LAB=rtl-05
```

运行以下测试：

- `tests/isa/int`，开关 `PLATFORM=rtl`
- `tests/rtl`（筛选 `difftest`）

## 思考题

- 哪些 A64 指令会同时读三个寄存器？这对前递网络有什么影响？
- 把分支决断提前到 ID 阶段有什么代价？

## 笔记

`make note LAB=rtl-05` 生成 [notes/rtl/rtl-05.md](../../../notes/rtl/rtl-05.md)。
