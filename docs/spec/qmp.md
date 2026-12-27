# QMP 子集

GUI 测试（`tools/guitest`）通过 QMP（QEMU Machine Protocol）控制虚拟机：截图、注入键盘和鼠标事件。QEMU 原生支持 QMP；one-emu 在 emu-16 实现下面这个子集，于是同一套 GUI 测试可以在两个平台上运行。

## 1. 传输

- 启动选项：QEMU `-qmp unix:路径,server=on,wait=off`；one-emu `--qmp unix:路径`（或 `tcp:端口`）。
- 每条消息是一行 JSON。连接后服务器先发问候：

  ```json
  {"QMP": {"version": {"qemu": {"major": 0, "minor": 0, "micro": 0}, "package": "one-emu"}, "capabilities": []}}
  ```

- 客户端必须先发 `qmp_capabilities`。成功回复 `{"return": {...}}`，失败回复 `{"error": {"class": "GenericError", "desc": "说明"}}`。服务器可以随时插入事件消息（`{"event": "名字", ...}`），客户端应跳过它们。

## 2. 命令

| 命令 | 参数 | 行为 |
|---|---|---|
| `qmp_capabilities` | 无 | 进入命令模式 |
| `query-status` | 无 | `{"return": {"status": "running", "running": true}}` |
| `screendump` | `{"filename": "路径"}` | 把当前扫描输出写成二进制 PPM（`P6`，8 位 RGB）。没有任何 `SET_SCANOUT` 之前写一张黑图 |
| `input-send-event` | `{"events": [ … ]}` | 依次注入事件，最后补一个 `EV_SYN` |
| `quit` | 无 | 回复后退出（退出码 0） |
| `system_powerdown` | 无 | 可选 |

`input-send-event` 的事件（与 QEMU 格式相同）：

```json
{"type": "key", "data": {"down": true, "key": {"type": "qcode", "data": "a"}}}
{"type": "btn", "data": {"down": true, "button": "left"}}
{"type": "abs", "data": {"axis": "x", "value": 16384}}
```

- `key` 送到键盘（槽位 3），`btn` 和 `abs` 送到绝对坐标指针（槽位 4）。`abs` 的取值范围是 0–32767，对应整个屏幕。
- `button` 取 `left`、`right`、`middle`，分别对应 `BTN_LEFT 0x110`、`BTN_RIGHT 0x111`、`BTN_MIDDLE 0x112`。

## 3. qcode 到 Linux 键码

one-emu 把 qcode 换成 Linux evdev 键码再交给 virtio-input，映射与 QEMU 相同。测试用到的子集：

| qcode | 键码 | qcode | 键码 | qcode | 键码 |
|---|---|---|---|---|---|
| `esc` | 1 | `1`…`9`、`0` | 2…10、11 | `minus` `equal` | 12、13 |
| `backspace` | 14 | `tab` | 15 | `q w e r t y u i o p` | 16–25 |
| `bracket_left` `bracket_right` | 26、27 | `ret` | 28 | `ctrl` | 29 |
| `a s d f g h j k l` | 30–38 | `semicolon` `apostrophe` `grave_accent` | 39、40、41 | `shift` | 42 |
| `backslash` | 43 | `z x c v b n m` | 44–50 | `comma` `dot` `slash` | 51、52、53 |
| `shift_r` | 54 | `alt` | 56 | `spc` | 57 |
| `f1`…`f10` | 59…68 | `home` `up` `pgup` | 102、103、104 | `left` `right` | 105、106 |
| `end` `down` `pgdn` | 107、108、109 | `insert` `delete` | 110、111 | `meta_l` | 125 |
