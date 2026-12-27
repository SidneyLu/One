# net-01 virtio-net 驱动、原始以太网帧、pcap 抓包

> 计算机网络 · 阶段三：向量、系统服务与网络 · 前置：[os-07](../os/os-07.md)

## 目标

- 复用 virtio 驱动框架，写 virtio-net 驱动（收发队列、MAC）
- 在内核里建立网络接口抽象（if0、lo）和收发路径
- 学会用 pcap 和 Wireshark/tcpdump 观察帧

## 阅读

- VIRTIO 1.2 §5.1
- Computer Networking: A Top-Down Approach 第 6 章（链路层）
- docs/spec/net.md

## 规格与接口

- 网卡就绪后打印 `[net] if0 up mac 52:54:00:12:34:56`（oneos-contract.md §1）
- 接收队列预先放满缓冲区，收到帧后在中断中取出、重新补充
- QEMU 抓包：`make run` 时加 `-object filter-dump,id=f0,netdev=n0,file=x.pcap`；one-emu 用 `--pcap`

## 建议步骤

1. 初始化 virtio-net 设备，读出 MAC
2. 实现发送：加 12 字节 virtio_net_hdr
3. 实现接收与中断处理
4. 把收到的帧按以太类型分发给上层（先打印出来）

## 验收

```sh
make test LAB=net-01
```

运行以下测试：

- `tests/os/boot`（筛选 `net_if0`）

启动日志行见 docs/spec/oneos-contract.md §1。

## 思考题

- 为什么接收缓冲区要预先放进队列？
- 以太网帧的最小长度是多少？短帧要怎么处理？

## 笔记

`make note LAB=net-01` 生成 [notes/net/net-01.md](../../../notes/net/net-01.md)。
