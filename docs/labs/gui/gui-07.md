# gui-07 联动演示：分形图、简易浏览器、小游戏

> 图形桌面 · 阶段四：桌面与闭环 · 前置：[gui-06](../gui/gui-06.md)、[net-07](../net/net-07.md)、[tc-13](../tc/tc-13.md)

## 目标

- 写 Mandelbrot 分形：标量、NEON、SVE2 三个版本，可调向量长度，显示耗时
- 写简易浏览器：HTTP 客户端加 HTML 子集渲染（标题、段落、链接、列表、pre、BMP 图片）
- 写一个小游戏（贪吃蛇或俄罗斯方块）

## 阅读

- The Mandelbrot set 与逃逸时间算法
- HTML 解析的简化方法（不必遵循完整标准）

## 规格与接口

- 分形渲染完成打印 `@gui fractal-done mode=… vl=… ms=… checksum=…`，三种模式的 checksum 必须相同
- 浏览器加载完成打印 `@gui browser-loaded url="…" status=… title="…"`；场景会让它打开宿主上的测试页面 http://10.0.2.2:18080/

## 建议步骤

1. 分形：先写标量版本，再写 NEON 与 SVE2 intrinsics 版本，最后试试 one-cc 的自动向量化
2. 浏览器：复用 wget 的 HTTP 代码，写一个容错的 HTML 分词器与排版
3. 游戏：用定时器驱动
4. 跑演示场景

## 验收

```sh
make test LAB=gui-07
```

运行以下测试：

- `tests/gui`（筛选 `demos`）

GUI 场景在 QEMU 中无头启动 OneOS（显卡、键盘、指针都在），通过 QMP 注入键鼠事件，按串口上的 `@gui` 钩子判断结果，截图与 `tests/gui/baseline/` 中的基线比较（没有基线时只保存截图）。钩子与场景格式见 docs/spec/gui-test-hooks.md；用 `make test LAB=… RECORD=1` 从你的实现录制基线。

## 思考题

- 分形计算中每个像素的迭代次数不同，向量化时怎么处理？
- 为什么三种实现的 checksum 能够完全相同？浮点运算顺序会影响吗？

## 笔记

`make note LAB=gui-07` 生成 [notes/gui/gui-07.md](../../../notes/gui/gui-07.md)。
