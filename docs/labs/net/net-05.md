# net-05 TCP（一）：状态机、连接管理与可靠传输

> 计算机网络 · 阶段三：向量、系统服务与网络 · 前置：[net-04](../net/net-04.md)

## 目标

- 实现 TCP 状态机、三次握手与四次挥手
- 实现序号、确认、超时重传、乱序重组与接收窗口
- 实现 listen/accept/connect/send/recv/shutdown

## 阅读

- RFC 9293（TCP）
- TCP/IP Illustrated Vol. 1 第 12–14 章
- Stanford CS144 的实验讲义（思路相通）

## 规格与接口

- `echod 端口 [次数]`：TCP 回显服务器，处理指定次数的连接后退出
- MSS 1460；最小 RTO 200 ms；TIME_WAIT 可以缩短到 2 秒（net.md §4）

## 建议步骤

1. 实现 TCB 与状态迁移
2. 实现发送缓冲、重传定时器与 RTT 估计
3. 实现接收缓冲与乱序段重组
4. 实现套接字接口与 echod
5. 跑 TCP 测试

## 验收

```sh
make test LAB=net-05
```

运行以下测试：

- `tests/net/prog`（筛选 `tcp`）
- `tests/net/scenarios`（筛选 `tcp_host`）

网络场景（`tests/net/scenarios/*.json`）在 OneOS 里执行命令，并配合宿主一侧的动作（HTTP 服务、TCP 连接）或 netsim 拓扑；格式见 tests/net/README.md。场景用到的命令与输出格式写在本讲义的规格中。

## 思考题

- 为什么需要 TIME_WAIT？
- Karn 算法解决了 RTT 估计的什么问题？

## 笔记

`make note LAB=net-05` 生成 [notes/net/net-05.md](../../../notes/net/net-05.md)。
