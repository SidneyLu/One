# emu-15 virtio-net 与网络后端：libslirp、netsim、pcap

> C 模拟器 one-emu · 阶段三：向量、系统服务与网络 · 前置：[emu-10](../emu/emu-10.md)

## 目标

- 在槽位 1（以及 5、6）实现 virtio-net
- 接两种后端：libslirp 用户态 NAT（含端口转发）和 netsim 的 UDP 封装
- 实现 `--pcap` 抓包

## 阅读

- VIRTIO 1.2 §5.1（网络设备）
- libslirp 的头文件 libslirp.h 与示例
- docs/spec/net.md

## 规格与接口

- `--net user,hostfwd=tcp::8080-:80,…` 与 QEMU 的端口转发语义相同
- `--net socket,udp=…,local=…,mac=…,if=n` 第 n 块网卡接 netsim
- virtio_net_hdr 为 12 字节，不提供任何卸载特性

## 建议步骤

1. 实现 virtio-net 的收发队列与配置空间（MAC）
2. 集成 libslirp：把它的轮询和定时器挂进主循环（`make emu EMU_PKGS="slirp"`）
3. 实现 UDP 后端
4. 用 OneOS 的网络实验（先在 QEMU 上调通）在 one-emu 上验证

## 验收

```sh
make test LAB=emu-15
```

运行以下测试：

- `tests/net/scenarios`（筛选 `ping|http`），开关 `PLATFORM=emu`

## 思考题

- libslirp 在宿主上如何“伪装”出一个网关和 DNS？
- 为什么 netsim 用 UDP 而不是 TCP 承载以太网帧？

## 笔记

`make note LAB=emu-15` 生成 [notes/emu/emu-15.md](../../../notes/emu/emu-15.md)。
