# gui-01 图形库：图元、alpha 混合、SIMD 位块传输、字体与中文

> 图形桌面 · 阶段四：桌面与闭环 · 前置：[os-14](../os/os-14.md)、[tc-13](../tc/tc-13.md)

## 目标

- 写 libgui 的绘图层：裁剪矩形、矩形填充、直线（Bresenham）、圆、圆角矩形
- 实现 Porter-Duff “over” 混合与位块传输，并用 NEON/SVE2 加速
- 渲染 PSF 位图字体与 Unifont 中文字形，支持 UTF-8

## 阅读

- Porter & Duff, Compositing Digital Images（1984）
- PC Screen Font（PSF2）格式说明
- GNU Unifont 的 .hex 格式
- Computer Graphics: Principles and Practice 中光栅化一章

## 规格与接口

- 像素格式 XRGB8888（与 virtio-gpu 的 B8G8R8X8 内存布局一致）
- 字体在镜像的 /share/fonts/terminus16.psf 与 /share/fonts/unifont.hex
- 测试程序 `/bin/gfxtest` 直接画到 /dev/fb0，画完打印 `@gui gfxtest-done`

## 建议步骤

1. 定义 `surface`（宽、高、跨度、像素指针）与裁剪
2. 实现各图元与混合
3. 分别用标量、NEON intrinsics、SVE2 intrinsics 写位块传输并比较速度
4. 解析 PSF2 与 Unifont，写 UTF-8 解码与文字渲染
5. 写 gfxtest：画出所有图元和一行中英文混排

## 验收

```sh
make test LAB=gui-01
```

运行以下测试：

- `tests/gui`（筛选 `gfx`）

GUI 场景在 QEMU 中无头启动 OneOS（显卡、键盘、指针都在），通过 QMP 注入键鼠事件，按串口上的 `@gui` 钩子判断结果，截图与 `tests/gui/baseline/` 中的基线比较（没有基线时只保存截图）。钩子与场景格式见 docs/spec/gui-test-hooks.md；用 `make test LAB=… RECORD=1` 从你的实现录制基线。

## 思考题

- 预乘 alpha 有什么好处？
- SVE2 写的位块传输为什么不需要处理“剩余的几个像素”？

## 笔记

`make note LAB=gui-01` 生成 [notes/gui/gui-01.md](../../../notes/gui/gui-01.md)。
