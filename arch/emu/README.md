# arch/emu（one-emu）

C 语言实现的 Armv9-A 子集模拟器：黄金模型、OneOS 的运行平台、RTL 对拍的参考。

- `src/main.c`：命令行前端（选项见 docs/spec/tool-cli.md）；
- `src/` 其余 `.c`：同时编进 `build/emu/libemu.a`；
- `include/one_emu.h`：库接口契约（见 docs/spec/difftest.md）。

现在 `main.c` 是占位程序，`libemu_stub.c` 让 RTL 测试平台在你实现之前也能链接。从 docs/labs/emu/emu-01.md 开始。到 emu-15/emu-16 需要 libslirp 和 SDL2 时，用 `make emu EMU_PKGS="sdl2 slirp"` 构建。
