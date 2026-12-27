# emu-11 性能模型：cache、分支预测、顺序流水线时序

> C 模拟器 one-emu · 阶段二：内核与编译器 · 前置：[emu-03](../emu/emu-03.md)

## 目标

- 给 one-emu 加上可配置的 cache 模拟器（L1I/L1D/L2，组相联，LRU/随机替换，写回）
- 实现几种分支预测器（静态、双模态、gshare、带 BTB 和返回地址栈）
- 用简单的五级流水线时序模型估算 CPI，理解冒险与停顿

## 阅读

- Computer Architecture: A Quantitative Approach（第 2 章存储层次、第 3 章与附录 C 流水线）
- Computer Organization and Design ARM Edition 第 4、5 章

## 规格与接口

- `--perf` 结束时向 stderr 输出 `perf.<名字> <数值>` 形式的行，至少包括 `insns`、`l1d.access`、`l1d.miss`、`bp.branch`、`bp.mispred`、`cycles`
- cache 与预测器参数用 `--cache l1d=32k:8:64` 和 `--bp gshare:12` 这样的选项给出（tests/emu/perf 中的测试使用它们）

## 建议步骤

1. 在访存路径上挂一个 cache 模型（只统计，不影响功能）
2. 在条件分支和间接分支处调用预测器并统计
3. 用指令类别、冒险和 cache 命中情况推算周期数
4. 用 tests/emu/perf 里的微基准验证：这些测试的期望值是可以手算出来的

## 验收

```sh
make test LAB=emu-11
```

运行以下测试：

- `tests/emu/perf`（筛选 `cache|bp`）

## 思考题

- 步长为 64 字节顺序扫描 4KB 数组，32KB 8 路 cache 会有多少次缺失？换成 4096 字节步长呢？
- gshare 为什么能预测出 `for (i = 0; i < 4; i++)` 这样的短循环？

## 笔记

`make note LAB=emu-11` 生成 [notes/emu/emu-11.md](../../../notes/emu/emu-11.md)。
