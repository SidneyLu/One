# net-04 UDP 与套接字层、DHCP、DNS

> 计算机网络 · 阶段三：向量、系统服务与网络 · 前置：[net-03](../net/net-03.md)、[os-13](../os/os-13.md)

## 目标

- 实现套接字层（Linux socket ABI 子集）与 UDP
- 写 DHCP 客户端（启动时获取地址）和 DNS 解析（one-libc 的 gethostbyname）

## 阅读

- RFC 768（UDP）、RFC 2131（DHCP）、RFC 1035（DNS）
- The Linux Programming Interface 第 56–59 章

## 规格与接口

- `/etc/net.conf` 为 `dhcp` 时获取地址并打印 `[net] dhcp if0 10.0.2.15/24`
- `host 名字` 打印 `名字 has address a.b.c.d`
- UDP 测试程序（tests/net/prog）在 Linux 上验证过，只用 libc.md 中的接口

## 建议步骤

1. 实现 socket/bind/connect/sendto/recvfrom 与端口表
2. 实现 UDP 收发与临时端口分配
3. 实现 DHCP 的 DISCOVER/OFFER/REQUEST/ACK
4. 实现 DNS 查询与 host 命令

## 验收

```sh
make test LAB=net-04
```

运行以下测试：

- `tests/os/boot`（筛选 `net_dhcp`）
- `tests/net/prog`（筛选 `udp`）
- `tests/net/scenarios`（筛选 `dns`）

网络场景（`tests/net/scenarios/*.json`）在 OneOS 里执行命令，并配合宿主一侧的动作（HTTP 服务、TCP 连接）或 netsim 拓扑；格式见 tests/net/README.md。场景用到的命令与输出格式写在本讲义的规格中。

## 思考题

- DHCP 在拿到地址之前用什么源地址发包？
- 为什么 DNS 通常用 UDP 而不是 TCP？

## 笔记

`make note LAB=net-04` 生成 [notes/net/net-04.md](../../../notes/net/net-04.md)。
