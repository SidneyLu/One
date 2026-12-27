# GUI 测试钩子与场景脚本

GUI 没有现成的参照渲染器，所以 GUI 测试不比较“画得对不对”，而是检查行为：测试通过 QMP 注入键鼠事件，桌面程序在**测试模式**下把关键事件写到串口，测试按正则表达式等待这些行。截图只用于防回归，基线由你自己的实现录制。

## 1. 测试模式

- 测试镜像里存在文件 `/etc/onetest` 时，init 为整个会话设置环境变量 `ONE_TEST=1`。
- 测试模式下，窗口服务器、桌面外壳和各应用把钩子行写到 `/dev/console`（内核控制台，也就是 UART）。每个钩子占一行，以 `@gui ` 开头，后面是 `键=值` 字段（值含空格时用双引号）。

## 2. 必须提供的钩子

| 钩子 | 时机 |
|---|---|
| `@gui ready width=1024 height=768` | 桌面已经画完、可以接收输入 |
| `@gui app-started name=名字 pid=N` | 应用进程启动 |
| `@gui window-created id=N app=名字 title="标题" x= y= w= h=` | 窗口创建 |
| `@gui window-focused id=N` | 焦点切换 |
| `@gui window-moved id=N x= y=` | 拖动结束 |
| `@gui window-closed id=N` | 窗口关闭 |
| `@gui key code=N down=0/1 target=窗口id` | 窗口服务器把按键交给某个窗口 |
| `@gui pointer x= y= buttons=掩码` | 鼠标按键状态变化时 |
| `@gui term-line id=N "文本"` | 终端模拟器每输出完整的一行（测试据此检查命令输出） |
| `@gui browser-loaded url="…" status=200 title="…"` | 浏览器加载完一个页面 |
| `@gui fractal-done mode=scalar/neon/sve2 vl=位数 ms=耗时 checksum=0x…` | 分形图渲染完成；三种模式的 checksum 必须相同 |
| `@gui monitor-sample cpu=百分比 mem=KiB` | 系统监视器每次刷新 |

单个实验的讲义可以再规定额外的钩子（例如 gui-01 的 `@gui gfxtest-done`、gui-03 的 `@gui widget …`）。

## 3. 桌面快捷键

测试用快捷键启动应用，所以桌面外壳必须支持：

| 快捷键 | 动作 |
|---|---|
| `ctrl-alt-t` | 终端 |
| `ctrl-alt-f` | 文件管理器 |
| `ctrl-alt-e` | 文本编辑器 |
| `ctrl-alt-m` | 系统监视器 |
| `ctrl-alt-b` | 浏览器 |
| `ctrl-alt-g` | 分形演示 |
| `alt-f4` | 关闭当前窗口 |

## 4. 场景脚本（`tests/gui/*.json`）

```json
{
  "name": "terminal-echo",
  "timeout": 180,
  "steps": [
    {"wait": "@gui ready"},
    {"key": "ctrl-alt-t"},
    {"wait": "@gui window-created .*app=term"},
    {"type": "echo hello\n"},
    {"wait": "@gui term-line .*\"hello\""},
    {"screenshot": "terminal", "mask": [[904, 744, 120, 24]], "tolerance": 0.01}
  ]
}
```

| 步骤 | 含义 |
|---|---|
| `{"wait": 正则, "timeout": 秒}` | 等串口出现匹配的行 |
| `{"type": 文本}` | 逐字符注入按键（大写和符号自动加 shift，`\n` 为回车） |
| `{"key": "ctrl-alt-t"}` | 组合键，键名用 qmp.md §3 的 qcode |
| `{"click": [x, y], "button": "left"}` | 在屏幕像素坐标处单击 |
| `{"drag": [[x1, y1], [x2, y2]]}` | 拖动 |
| `{"move": [x, y]}` | 移动指针 |
| `{"sleep": 毫秒}` | 等待 |
| `{"screenshot": 名字, "mask": [[x, y, w, h], …], "tolerance": 比例}` | 截图并与基线比较；`mask` 中的区域（例如时钟）不参与比较；`tolerance` 是允许不同的像素比例 |

基线保存在 `tests/gui/baseline/<场景>-<名字>.ppm`。用 `make test SUITE=gui RECORD=1` 从你的实现录制或更新基线；没有基线时截图步骤只保存图片，不做比较。
