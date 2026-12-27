# gui-04 桌面外壳：壁纸、任务栏、启动器、窗口切换

> 图形桌面 · 阶段四：桌面与闭环 · 前置：[gui-03](../gui/gui-03.md)

## 目标

- 写桌面外壳 /bin/desktop：壁纸、底部任务栏（窗口列表、时钟）、启动菜单
- 实现 gui-test-hooks.md §3 的快捷键与窗口切换

## 阅读

- docs/spec/gui-test-hooks.md §3

## 规格与接口

- init 在检测到 /dev/fb0 时启动 wm 和 desktop；串口上的 shell 仍然可用
- 左下角开始按钮打开启动菜单

## 建议步骤

1. 让 init 启动图形会话
2. 画壁纸（程序生成的渐变即可，不需要图片）与任务栏
3. 实现启动菜单与快捷键
4. 跑桌面场景

## 验收

```sh
make test LAB=gui-04
```

运行以下测试：

- `tests/gui`（筛选 `desktop`）

GUI 场景在 QEMU 中无头启动 OneOS（显卡、键盘、指针都在），通过 QMP 注入键鼠事件，按串口上的 `@gui` 钩子判断结果，截图与 `tests/gui/baseline/` 中的基线比较（没有基线时只保存截图）。钩子与场景格式见 docs/spec/gui-test-hooks.md；用 `make test LAB=… RECORD=1` 从你的实现录制基线。

## 思考题

- 桌面外壳应该是窗口服务器的一部分还是一个普通客户端？
- 时钟每秒刷新一次，怎样避免整屏重绘？

## 笔记

`make note LAB=gui-04` 生成 [notes/gui/gui-04.md](../../../notes/gui/gui-04.md)。
