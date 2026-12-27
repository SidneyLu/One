# emu-10 virtio-mmio 传输层与 virtio-blk

> C 模拟器 one-emu · 阶段二：内核与编译器 · 前置：[emu-08](../emu/emu-08.md)

## 目标

- 实现 virtio 1.x 的 MMIO 传输层与 split virtqueue（设备端）
- 在槽位 0 上实现 virtio-blk，让 OneOS 能读写磁盘镜像

## 阅读

- OASIS Virtual I/O Device (VIRTIO) Version 1.2：§2（基本设施）、§4.2（MMIO）、§5.2（块设备）
- docs/spec/platform.md §8.2
- xv6-riscv 的 virtio_disk.c（驱动端，帮助理解协议）

## 规格与接口

- Version 寄存器为 2，必须协商 VIRTIO_F_VERSION_1；空槽位 DeviceID = 0
- 完成一个请求后更新 used ring 并触发 INTID 48

## 建议步骤

1. 实现 MMIO 寄存器组和设备状态机（ACKNOWLEDGE → DRIVER → FEATURES_OK → DRIVER_OK）
2. 实现通用的 virtqueue 处理：读 avail ring、遍历描述符链、写 used ring
3. 在其上实现 virtio-blk 的 IN/OUT
4. 用 OneOS（os-07，先在 QEMU 上调通）在 one-emu 上读写同一个镜像

## 验收

```sh
make test LAB=emu-10
```

运行以下测试：

- `tests/isa/sys`（筛选 `/virtio_probe`），开关 `PLATFORM=emu`
- `tests/consistency`（筛选 `blk`），开关 `PLATFORM=emu`

## 思考题

- 描述符链为什么允许一部分可读、一部分可写？
- virtio 的“通知”与“中断”分别是哪个方向？

## 笔记

`make note LAB=emu-10` 生成 [notes/emu/emu-10.md](../../../notes/emu/emu-10.md)。
