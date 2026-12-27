# gui-02 窗口服务器：合成、窗口协议、焦点与拖动

> 图形桌面 · 阶段四：桌面与闭环 · 前置：[gui-01](../gui/gui-01.md)、[os-13](../os/os-13.md)

## 目标

- 写窗口服务器 /bin/wm：独占帧缓冲与输入设备，按 Z 序合成窗口与鼠标指针
- 设计窗口协议：客户端经 AF_UNIX 连接，用 memfd 共享窗口缓冲区（SCM_RIGHTS 传递）
- 实现焦点、标题栏拖动、损伤区域重绘

## 阅读

- Wayland 协议概览（思路：客户端渲染、服务器合成）
- X Window System 的历史设计（对比）
- docs/spec/gui-test-hooks.md

## 规格与接口

- 监听 `/run/wm.sock`；桌面就绪时打印 `@gui ready width=1024 height=768`
- 窗口创建、聚焦、移动、关闭时打印对应钩子
- 测试客户端 `/bin/wintest`：打开两个窗口（标题 A、B），各自填充不同颜色

## 建议步骤

1. 设计消息格式（创建窗口、提交缓冲区、损伤矩形、输入事件）
2. 实现服务器主循环（epoll：监听套接字、客户端、输入设备）
3. 实现合成与损伤跟踪
4. 实现焦点与拖动
5. 写 wintest，跑窗口场景

## 验收

```sh
make test LAB=gui-02
```

运行以下测试：

- `tests/gui`（筛选 `windows`）

GUI 场景在 QEMU 中无头启动 OneOS（显卡、键盘、指针都在），通过 QMP 注入键鼠事件，按串口上的 `@gui` 钩子判断结果，截图与 `tests/gui/baseline/` 中的基线比较（没有基线时只保存截图）。钩子与场景格式见 docs/spec/gui-test-hooks.md；用 `make test LAB=… RECORD=1` 从你的实现录制基线。

## 思考题

- 为什么让客户端自己渲染、服务器只做合成？
- 只重绘损伤区域时如何处理窗口重叠？

## 笔记

`make note LAB=gui-02` 生成 [notes/gui/gui-02.md](../../../notes/gui/gui-02.md)。
