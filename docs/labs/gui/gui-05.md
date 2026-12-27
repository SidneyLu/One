# gui-05 终端模拟器

> 图形桌面 · 阶段四：桌面与闭环 · 前置：[gui-03](../gui/gui-03.md)、[os-12](../os/os-12.md)

## 目标

- 写终端模拟器 /bin/term：通过伪终端运行 shell
- 实现 VT100/ANSI 转义序列子集（光标移动、清屏、颜色）、回滚缓冲与中文字符宽度

## 阅读

- ECMA-48 / VT100 User Guide 中常用控制序列
- The TTY demystified

## 规格与接口

- 每输出完整一行打印 `@gui term-line id=<窗口> "<文本>"`（测试据此检查命令输出）
- 支持 SGR 30–37、40–47、90–97、0；CSI A/B/C/D/H/J/K

## 建议步骤

1. 打开 PTY，fork 出 shell
2. 实现字符网格与转义序列状态机
3. 实现键盘输入到 PTY 的转换（包括 ctrl 组合键）
4. 实现滚动与回滚
5. 跑终端场景

## 验收

```sh
make test LAB=gui-05
```

运行以下测试：

- `tests/gui`（筛选 `terminal`）

GUI 场景在 QEMU 中无头启动 OneOS（显卡、键盘、指针都在），通过 QMP 注入键鼠事件，按串口上的 `@gui` 钩子判断结果，截图与 `tests/gui/baseline/` 中的基线比较（没有基线时只保存截图）。钩子与场景格式见 docs/spec/gui-test-hooks.md；用 `make test LAB=… RECORD=1` 从你的实现录制基线。

## 思考题

- 终端模拟器、行规程和 shell 各负责什么？
- 中文字符为什么占两个单元格？

## 笔记

`make note LAB=gui-05` 生成 [notes/gui/gui-05.md](../../../notes/gui/gui-05.md)。
