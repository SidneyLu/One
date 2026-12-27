# os/gui

图形桌面（gui 线）。`gui/libgui/` 编成 `build/os/libgui.a`，其余每个子目录是一个应用（窗口服务器、桌面外壳、终端、文件管理器 ……），链接 libgui 和 one-libc，安装到 `/bin/`。测试模式下的串口钩子见 docs/spec/gui-test-hooks.md。
