# net-06 TCP（二）：流量控制与拥塞控制

> 计算机网络 · 阶段三：向量、系统服务与网络 · 前置：[net-05](../net/net-05.md)

## 目标

- 实现滑动窗口流量控制与零窗口探测
- 实现 Reno/NewReno：慢启动、拥塞避免、快速重传与快速恢复（CUBIC 选做）
- 在 netsim 中注入丢包和时延，记录并画出拥塞窗口曲线

## 阅读

- RFC 5681（拥塞控制）、RFC 6582（NewReno）
- Computer Networking: A Top-Down Approach 第 3.6、3.7 节

## 规格与接口

- 每次 cwnd 变化向 `/proc/net/tcpprobe` 记录一行（net.md §5）
- `tcpsend 地址 端口 字节数` 与 `tcprecv 端口`：传输随机数据，结束时打印字节数和校验和

## 建议步骤

1. 实现窗口更新与持续定时器
2. 实现拥塞状态机
3. 写 tcpsend/tcprecv
4. 在有损拓扑中传输并检查校验和
5. 把 tcpprobe 数据画成曲线（宿主上用任意工具）

## 验收

```sh
make test LAB=net-06
```

运行以下测试：

- `tests/net/scenarios`（筛选 `tcp_lossy`）

网络场景（`tests/net/scenarios/*.json`）在 OneOS 里执行命令，并配合宿主一侧的动作（HTTP 服务、TCP 连接）或 netsim 拓扑；格式见 tests/net/README.md。场景用到的命令与输出格式写在本讲义的规格中。

## 思考题

- 快速恢复期间为什么要“膨胀”拥塞窗口？
- 高时延带宽积的链路上 Reno 有什么问题？

## 笔记

`make note LAB=net-06` 生成 [notes/net/net-06.md](../../../notes/net/net-06.md)。
