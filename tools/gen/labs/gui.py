# Lab data: graphical desktop (user space on OneOS). Rendered by tools/gen/gen_labs.py.


def T(suite, filter=None, **knobs):
    t = {"suite": suite}
    if filter:
        t["filter"] = filter
    if knobs:
        t["knobs"] = knobs
    return t


SCEN = "GUI 场景在 QEMU 中无头启动 OneOS（显卡、键盘、指针都在），通过 QMP 注入键鼠事件，按串口上的 `@gui` 钩子判断结果，截图与 `tests/gui/baseline/` 中的基线比较（没有基线时只保存截图）。钩子与场景格式见 docs/spec/gui-test-hooks.md；用 `make test LAB=… RECORD=1` 从你的实现录制基线。"

LABS = [
    dict(
        id="gui-01", title="图形库：图元、alpha 混合、SIMD 位块传输、字体与中文", phase=4, pre=["os-14", "tc-13"],
        goal=["写 libgui 的绘图层：裁剪矩形、矩形填充、直线（Bresenham）、圆、圆角矩形", "实现 Porter-Duff “over” 混合与位块传输，并用 NEON/SVE2 加速",
              "渲染 PSF 位图字体与 Unifont 中文字形，支持 UTF-8"],
        read=["Porter & Duff, Compositing Digital Images（1984）", "PC Screen Font（PSF2）格式说明", "GNU Unifont 的 .hex 格式",
              "Computer Graphics: Principles and Practice 中光栅化一章"],
        spec=["像素格式 XRGB8888（与 virtio-gpu 的 B8G8R8X8 内存布局一致）", "字体在镜像的 /share/fonts/terminus16.psf 与 /share/fonts/unifont.hex",
              "测试程序 `/bin/gfxtest` 直接画到 /dev/fb0，画完打印 `@gui gfxtest-done`"],
        steps=["定义 `surface`（宽、高、跨度、像素指针）与裁剪", "实现各图元与混合", "分别用标量、NEON intrinsics、SVE2 intrinsics 写位块传输并比较速度",
               "解析 PSF2 与 Unifont，写 UTF-8 解码与文字渲染", "写 gfxtest：画出所有图元和一行中英文混排"],
        tests=[T("gui", r"gfx")], accept=SCEN,
        think=["预乘 alpha 有什么好处？", "SVE2 写的位块传输为什么不需要处理“剩余的几个像素”？"]),
    dict(
        id="gui-02", title="窗口服务器：合成、窗口协议、焦点与拖动", phase=4, pre=["gui-01", "os-13"],
        goal=["写窗口服务器 /bin/wm：独占帧缓冲与输入设备，按 Z 序合成窗口与鼠标指针", "设计窗口协议：客户端经 AF_UNIX 连接，用 memfd 共享窗口缓冲区（SCM_RIGHTS 传递）",
              "实现焦点、标题栏拖动、损伤区域重绘"],
        read=["Wayland 协议概览（思路：客户端渲染、服务器合成）", "X Window System 的历史设计（对比）", "docs/spec/gui-test-hooks.md"],
        spec=["监听 `/run/wm.sock`；桌面就绪时打印 `@gui ready width=1024 height=768`", "窗口创建、聚焦、移动、关闭时打印对应钩子",
              "测试客户端 `/bin/wintest`：打开两个窗口（标题 A、B），各自填充不同颜色"],
        steps=["设计消息格式（创建窗口、提交缓冲区、损伤矩形、输入事件）", "实现服务器主循环（epoll：监听套接字、客户端、输入设备）",
               "实现合成与损伤跟踪", "实现焦点与拖动", "写 wintest，跑窗口场景"],
        tests=[T("gui", r"windows")], accept=SCEN,
        think=["为什么让客户端自己渲染、服务器只做合成？", "只重绘损伤区域时如何处理窗口重叠？"]),
    dict(
        id="gui-03", title="控件库与事件循环", phase=4, pre=["gui-02"],
        goal=["在 libgui 中实现事件循环（窗口事件、定时器、文件描述符）", "实现控件：标签、按钮、文本框（光标与选择）、列表与滚动、菜单、复选框",
              "实现盒式布局与键盘焦点导航"],
        read=["任意一个成熟 GUI 库的控件模型（如 GTK 的 widget 生命周期）", "Dear ImGui 与保留模式 GUI 的对比文章"],
        spec=["测试程序 `/bin/widgetdemo`：每个控件产生事件时打印 `@gui widget name=<名字> event=<click|change|select>`",
              "`ONE_TEST=1` 时 widgetdemo 自己依次触发一次 click、一次 change、一次 select，测试不用点击"],
        steps=["定义控件基类（绘制、布局、事件处理函数指针）", "实现布局与重绘调度", "逐个实现控件", "写 widgetdemo，跑控件场景"],
        tests=[T("gui", r"widgets")], accept=SCEN,
        think=["保留模式与立即模式 GUI 各适合什么场景？", "文本框中的中文光标移动要注意什么？"]),
    dict(
        id="gui-04", title="桌面外壳：壁纸、任务栏、启动器、窗口切换", phase=4, pre=["gui-03"],
        goal=["写桌面外壳 /bin/desktop：壁纸、底部任务栏（窗口列表、时钟）、启动菜单", "实现 gui-test-hooks.md §3 的快捷键与窗口切换"],
        read=["docs/spec/gui-test-hooks.md §3"],
        spec=["init 在检测到 /dev/fb0 时启动 wm 和 desktop；串口上的 shell 仍然可用", "左下角开始按钮打开启动菜单"],
        steps=["让 init 启动图形会话", "画壁纸（程序生成的渐变即可，不需要图片）与任务栏", "实现启动菜单与快捷键", "跑桌面场景"],
        tests=[T("gui", r"desktop")], accept=SCEN,
        think=["桌面外壳应该是窗口服务器的一部分还是一个普通客户端？", "时钟每秒刷新一次，怎样避免整屏重绘？"]),
    dict(
        id="gui-05", title="终端模拟器", phase=4, pre=["gui-03", "os-12"],
        goal=["写终端模拟器 /bin/term：通过伪终端运行 shell", "实现 VT100/ANSI 转义序列子集（光标移动、清屏、颜色）、回滚缓冲与中文字符宽度"],
        read=["ECMA-48 / VT100 User Guide 中常用控制序列", "The TTY demystified"],
        spec=["每输出完整一行打印 `@gui term-line id=<窗口> \"<文本>\"`（测试据此检查命令输出）", "支持 SGR 30–37、40–47、90–97、0；CSI A/B/C/D/H/J/K"],
        steps=["打开 PTY，fork 出 shell", "实现字符网格与转义序列状态机", "实现键盘输入到 PTY 的转换（包括 ctrl 组合键）", "实现滚动与回滚", "跑终端场景"],
        tests=[T("gui", r"terminal")], accept=SCEN,
        think=["终端模拟器、行规程和 shell 各负责什么？", "中文字符为什么占两个单元格？"]),
    dict(
        id="gui-06", title="常用应用：文件管理器、编辑器、图片查看器、系统监视器", phase=4, pre=["gui-05", "os-10"],
        goal=["写文件管理器、文本编辑器（支持中文）、BMP 图片查看器", "写系统监视器：进程、CPU 与内存、网络流量、性能计数器与 SVE 向量长度"],
        read=["BMP 文件格式", "gap buffer 与 piece table（编辑器数据结构）"],
        spec=["编辑器保存文件后，终端里 `cat` 能看到内容（场景会这样检查）", "系统监视器每次刷新打印 `@gui monitor-sample cpu=… mem=…`"],
        steps=["文件管理器：列目录、双击打开（交给编辑器或查看器）", "编辑器：gap buffer、光标、滚动、保存", "图片查看器：解析 BMP 并缩放显示",
               "系统监视器：读 /proc，画曲线", "跑应用场景"],
        tests=[T("gui", r"apps")], accept=SCEN,
        think=["gap buffer 在什么操作下最慢？", "CPU 使用率是怎么从 /proc 的计数里算出来的？"]),
    dict(
        id="gui-07", title="联动演示：分形图、简易浏览器、小游戏", phase=4, pre=["gui-06", "net-07", "tc-13"],
        goal=["写 Mandelbrot 分形：标量、NEON、SVE2 三个版本，可调向量长度，显示耗时", "写简易浏览器：HTTP 客户端加 HTML 子集渲染（标题、段落、链接、列表、pre、BMP 图片）",
              "写一个小游戏（贪吃蛇或俄罗斯方块）"],
        read=["The Mandelbrot set 与逃逸时间算法", "HTML 解析的简化方法（不必遵循完整标准）"],
        spec=["分形渲染完成打印 `@gui fractal-done mode=… vl=… ms=… checksum=…`，三种模式的 checksum 必须相同",
              "浏览器加载完成打印 `@gui browser-loaded url=\"…\" status=… title=\"…\"`；场景会让它打开宿主上的测试页面 http://10.0.2.2:18080/"],
        steps=["分形：先写标量版本，再写 NEON 与 SVE2 intrinsics 版本，最后试试 one-cc 的自动向量化", "浏览器：复用 wget 的 HTTP 代码，写一个容错的 HTML 分词器与排版",
               "游戏：用定时器驱动", "跑演示场景"],
        tests=[T("gui", r"demos")], accept=SCEN,
        think=["分形计算中每个像素的迭代次数不同，向量化时怎么处理？", "为什么三种实现的 checksum 能够完全相同？浮点运算顺序会影响吗？"]),
]
