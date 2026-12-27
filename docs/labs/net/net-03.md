# net-03 IPv4 与 ICMP：路由表与 ping

> 计算机网络 · 阶段三：向量、系统服务与网络 · 前置：[net-02](../net/net-02.md)

## 目标

- 实现 IPv4 收发、首部校验和与按最长前缀匹配的路由表
- 实现 ICMP 回显与 ping 命令
- 实现 loopback 接口

## 阅读

- RFC 791（IP）、RFC 792（ICMP）
- Computer Networking: A Top-Down Approach 第 4 章

## 规格与接口

- `ping [-c N] 地址`：每个回复打印一行，结束时打印 `N packets transmitted, M received`
- SOCK_RAW + IPPROTO_ICMP 的套接字（net.md §3），ping 用它实现
- `ifconfig` 显示接口与地址（格式自定），`route` 显示路由表

## 建议步骤

1. 实现 IP 输入：校验、按目的地址交付或丢弃
2. 实现 IP 输出：查路由、ARP、发送
3. 实现 ICMP 回显请求/应答
4. 实现 raw socket 与 ping

## 验收

```sh
make test LAB=net-03
```

运行以下测试：

- `tests/net/scenarios`（筛选 `ping`）

网络场景（`tests/net/scenarios/*.json`）在 OneOS 里执行命令，并配合宿主一侧的动作（HTTP 服务、TCP 连接）或 netsim 拓扑；格式见 tests/net/README.md。场景用到的命令与输出格式写在本讲义的规格中。

## 思考题

- 校验和为什么用反码求和？
- 最长前缀匹配可以用什么数据结构加速？

## 笔记

`make note LAB=net-03` 生成 [notes/net/net-03.md](../../../notes/net/net-03.md)。
