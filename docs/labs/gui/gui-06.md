# gui-06 常用应用：文件管理器、编辑器、图片查看器、系统监视器

> 图形桌面 · 阶段四：桌面与闭环 · 前置：[gui-05](../gui/gui-05.md)、[os-10](../os/os-10.md)

## 目标

- 写文件管理器、文本编辑器（支持中文）、BMP 图片查看器
- 写系统监视器：进程、CPU 与内存、网络流量、性能计数器与 SVE 向量长度

## 阅读

- BMP 文件格式
- gap buffer 与 piece table（编辑器数据结构）

## 规格与接口

- 编辑器保存文件后，终端里 `cat` 能看到内容（场景会这样检查）
- 系统监视器每次刷新打印 `@gui monitor-sample cpu=… mem=…`

## 建议步骤

1. 文件管理器：列目录、双击打开（交给编辑器或查看器）
2. 编辑器：gap buffer、光标、滚动、保存
3. 图片查看器：解析 BMP 并缩放显示
4. 系统监视器：读 /proc，画曲线
5. 跑应用场景

## 验收

```sh
make test LAB=gui-06
```

运行以下测试：

- `tests/gui`（筛选 `apps`）

GUI 场景在 QEMU 中无头启动 OneOS（显卡、键盘、指针都在），通过 QMP 注入键鼠事件，按串口上的 `@gui` 钩子判断结果，截图与 `tests/gui/baseline/` 中的基线比较（没有基线时只保存截图）。钩子与场景格式见 docs/spec/gui-test-hooks.md；用 `make test LAB=… RECORD=1` 从你的实现录制基线。

## 思考题

- gap buffer 在什么操作下最慢？
- CPU 使用率是怎么从 /proc 的计数里算出来的？

## 笔记

`make note LAB=gui-06` 生成 [notes/gui/gui-06.md](../../../notes/gui/gui-06.md)。
