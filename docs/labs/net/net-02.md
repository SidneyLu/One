# net-02 以太网与 ARP

> 计算机网络 · 阶段三：向量、系统服务与网络 · 前置：[net-01](../net/net-01.md)

## 目标

- 实现以太网帧的解析与构造
- 实现 ARP：请求、应答、缓存与超时，以及发送时的地址解析等待队列

## 阅读

- RFC 826（ARP）
- TCP/IP Illustrated Vol. 1 第 4 章

## 规格与接口

- 启动时解析网关地址并打印 `[net] gateway 10.0.2.2 is 52:55:0a:00:02:02`
- ARP 缓存项至少保留 60 秒；收到发给本机的请求必须应答
- `/proc/net/arp` 或 `arp` 命令显示缓存（格式自定）

## 建议步骤

1. 实现 ARP 报文的收发
2. 实现缓存与过期
3. 发送 IP 包前查缓存，未命中时挂起并发请求

## 验收

```sh
make test LAB=net-02
```

运行以下测试：

- `tests/os/boot`（筛选 `net_arp`）

启动日志行见 docs/spec/oneos-contract.md §1。

## 思考题

- 免费 ARP（gratuitous ARP）有什么用？
- ARP 欺骗是怎么回事？

## 笔记

`make note LAB=net-02` 生成 [notes/net/net-02.md](../../../notes/net/net-02.md)。
