# emu-16 virtio-gpu、virtio-input、SDL2 窗口与 QMP

> C 模拟器 one-emu · 阶段四：桌面与闭环 · 前置：[emu-10](../emu/emu-10.md)

## 目标

- 实现 virtio-gpu 2D 与两个 virtio-input 设备
- 用 SDL2 显示扫描输出（通过 WSLg 出现在 Windows 桌面上）
- 实现 qmp.md 规定的 QMP 子集，让 GUI 测试也能在 one-emu 上运行

## 阅读

- VIRTIO 1.2 §5.7（GPU）与 §5.8（Input）
- SDL2 文档：SDL_CreateWindow、SDL_UpdateTexture、事件循环
- docs/spec/qmp.md

## 规格与接口

- `--gui` 打开窗口，`--headless` 只有设备；`--qmp unix:路径`
- screendump 写 P6 PPM
- qcode 到 Linux 键码的映射与 QEMU 相同

## 建议步骤

1. 实现 gpu 的资源、backing、scanout、transfer、flush 命令
2. 把扫描输出交给 SDL 纹理，把 SDL 事件变成 virtio-input 事件
3. 实现 QMP 的 JSON 收发与命令
4. 跑 GUI 场景和一致性检查（截图必须与 QEMU 一致）

## 验收

```sh
make test LAB=emu-16
```

运行以下测试：

- `tests/gui`，开关 `PLATFORM=emu`
- `tests/consistency`（筛选 `gpu`），开关 `PLATFORM=emu`

## 思考题

- 为什么 virtio-gpu 需要“TRANSFER_TO_HOST”和“RESOURCE_FLUSH”两步？
- 绝对坐标指针（tablet）为什么比相对鼠标更适合自动化测试？

## 笔记

`make note LAB=emu-16` 生成 [notes/emu/emu-16.md](../../../notes/emu/emu-16.md)。
