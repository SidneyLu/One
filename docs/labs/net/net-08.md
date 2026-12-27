# net-08 网络层路由：转发与距离向量路由

> 计算机网络 · 阶段三：向量、系统服务与网络 · 前置：[net-03](../net/net-03.md)

## 目标

- 让 OneOS 作为路由器：IP 转发、TTL 递减、ICMP 差错报文
- 写距离向量路由守护进程 ripd，在多路由器拓扑中收敛
- 在 netsim 中搭建多节点拓扑做实验

## 阅读

- RFC 2453（RIP v2）
- Computer Networking: A Top-Down Approach 第 5 章（路由算法）
- docs/spec/net.md §2（netsim）

## 规格与接口

- `/etc/net.conf` 中 `forward on` 打开转发；接口地址由 netsim 写入
- `ripd`：每 5 秒广播路由表，`route` 显示学到的路由（标记来源）

## 建议步骤

1. 实现多接口与转发路径
2. 实现 TTL 超时与目的不可达
3. 写 ripd（水平分割、毒性逆转）
4. 跑路由场景，观察链路断开后的重新收敛

## 验收

```sh
make test LAB=net-08
```

运行以下测试：

- `tests/net/scenarios`（筛选 `route|rip|traceroute`）

网络场景（`tests/net/scenarios/*.json`）在 OneOS 里执行命令，并配合宿主一侧的动作（HTTP 服务、TCP 连接）或 netsim 拓扑；格式见 tests/net/README.md。场景用到的命令与输出格式写在本讲义的规格中。

## 思考题

- “计数到无穷”问题是怎么产生的？毒性逆转能完全解决吗？
- 链路状态路由与距离向量路由的取舍？

## 笔记

`make note LAB=net-08` 生成 [notes/net/net-08.md](../../../notes/net/net-08.md)。
