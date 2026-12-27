# gui-03 控件库与事件循环

> 图形桌面 · 阶段四：桌面与闭环 · 前置：[gui-02](../gui/gui-02.md)

## 目标

- 在 libgui 中实现事件循环（窗口事件、定时器、文件描述符）
- 实现控件：标签、按钮、文本框（光标与选择）、列表与滚动、菜单、复选框
- 实现盒式布局与键盘焦点导航

## 阅读

- 任意一个成熟 GUI 库的控件模型（如 GTK 的 widget 生命周期）
- Dear ImGui 与保留模式 GUI 的对比文章

## 规格与接口

- 测试程序 `/bin/widgetdemo`：每个控件产生事件时打印 `@gui widget name=<名字> event=<click|change|select>`
- `ONE_TEST=1` 时 widgetdemo 自己依次触发一次 click、一次 change、一次 select，测试不用点击

## 建议步骤

1. 定义控件基类（绘制、布局、事件处理函数指针）
2. 实现布局与重绘调度
3. 逐个实现控件
4. 写 widgetdemo，跑控件场景

## 验收

```sh
make test LAB=gui-03
```

运行以下测试：

- `tests/gui`（筛选 `widgets`）

GUI 场景在 QEMU 中无头启动 OneOS（显卡、键盘、指针都在），通过 QMP 注入键鼠事件，按串口上的 `@gui` 钩子判断结果，截图与 `tests/gui/baseline/` 中的基线比较（没有基线时只保存截图）。钩子与场景格式见 docs/spec/gui-test-hooks.md；用 `make test LAB=… RECORD=1` 从你的实现录制基线。

## 思考题

- 保留模式与立即模式 GUI 各适合什么场景？
- 文本框中的中文光标移动要注意什么？

## 笔记

`make note LAB=gui-03` 生成 [notes/gui/gui-03.md](../../../notes/gui/gui-03.md)。
