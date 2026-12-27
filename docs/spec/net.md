# 网络规格

客户机一侧（virtio-net 驱动、协议栈、套接字层、网络应用）全部由你实现；宿主一侧借用现成的组件：QEMU 内置的 slirp、one-emu 链接的 libslirp（用户态 NAT，不需要 root），以及 `tools/netsim`（多节点实验床）。

## 1. 用户态 NAT 网络（`NET=user`，默认）

| 地址 | 角色 |
|---|---|
| `10.0.2.15/24` | OneOS（DHCP 分配；DHCP 实现之前用静态配置） |
| `10.0.2.2` | 网关，也代表宿主机：访问 `10.0.2.2:端口` 就是访问 WSL 里的 `127.0.0.1:端口` |
| `10.0.2.3` | DNS 服务器（转发给宿主的解析器） |

端口转发（QEMU 和 one-emu 相同，宿主监听所有地址，Windows 上可直接用 `localhost` 访问）：

| 宿主端口 | OneOS 端口 | 用途 |
|---|---|---|
| 8080 | 80 | httpd，Windows 浏览器打开 `http://localhost:8080/`（M7） |
| 2323 | 23 | 远程 shell（选做） |
| 5555 | 5555 | 测试用的回显服务 |

OneOS 的配置文件：`/etc/net.conf`（一行一项：`dhcp` 或 `addr 10.0.2.15/24`、`gateway 10.0.2.2`），`/etc/resolv.conf`（`nameserver 10.0.2.3`）。

## 2. 多节点实验床（`NET=netsim`）

`tools/netsim` 用 UDP 把多个 QEMU/one-emu 实例连成二层网络，并在中间注入丢包、时延和乱序，用于路由（net-08）和拥塞控制（net-06）实验。

- **封装**：每个以太网帧（不含 FCS）作为一个 UDP 数据报的载荷，这是 QEMU `-netdev socket,udp=…` 的格式。netsim 为每个节点接口分配一个“交换机端口”（UDP 端口）。
- **节点接口**：QEMU 用 `-netdev socket,id=nX,udp=127.0.0.1:<交换机端口>,localaddr=127.0.0.1:<本地端口>`；one-emu 用 `--net socket,udp=127.0.0.1:<交换机端口>,local=127.0.0.1:<本地端口>,mac=…,if=n`。第 n 块网卡（n = 0, 1, 2）占 virtio 槽位 1、5、6（见 platform.md §8.2）。
- **MAC 地址**：`52:54:00:00:<节点号>:<接口号>`（十六进制）。
- **拓扑文件**（JSON）：

  ```json
  {
    "segments": {
      "lan1": {"delay_ms": 1},
      "wan":  {"delay_ms": 20, "jitter_ms": 5, "loss": 0.02, "reorder": 0.01, "rate_kbps": 2000}
    },
    "nodes": {
      "h1": {"platform": "qemu", "ifs": [{"segment": "lan1", "addr": "192.168.1.10/24", "gateway": "192.168.1.1"}]},
      "r1": {"platform": "emu",  "ifs": [{"segment": "lan1", "addr": "192.168.1.1/24"},
                                         {"segment": "wan",  "addr": "10.10.0.1/30"}]},
      "linux": {"type": "tap", "ifs": [{"segment": "wan", "addr": "10.10.0.2/30"}]}
    },
    "pcap": "build/netsim/capture"
  }
  ```

  每个 segment 是一个学习型交换机，损伤参数作用于从该 segment 发往节点的帧：`loss`（丢包概率）、`delay_ms`/`jitter_ms`（均匀抖动）、`reorder`（额外延迟一个随机时间的概率）、`dup`（复制概率）、`rate_kbps`（令牌桶限速）。`"type": "tap"` 的节点通过 WSL 的 TAP 设备把宿主 Linux 协议栈接进拓扑作为参照节点（第一次需要 root 创建 TAP，见 netsim 的 `--help`）。
- **抓包**：每个 segment 一个 pcap 文件（`LINKTYPE_ETHERNET`），可以用 Windows 上的 Wireshark 或 WSL 里的 `tcpdump -r` 打开。
- **节点配置注入**：netsim 启动节点前，把该节点的 `ifs` 写进镜像副本的 `/etc/net.conf`（`if0 addr 192.168.1.10/24`、`if0 gateway 192.168.1.1` 等），所以 OneOS 必须支持按接口号配置地址。

## 3. 套接字 ABI 常量

- 协议族：`AF_UNIX 1`、`AF_INET 2`；类型：`SOCK_STREAM 1`、`SOCK_DGRAM 2`、`SOCK_RAW 3`（ping 使用 `SOCK_RAW` + `IPPROTO_ICMP 1`，OneOS 不检查权限），可与 `SOCK_NONBLOCK 04000`、`SOCK_CLOEXEC 02000000` 按位或。
- 协议：`IPPROTO_IP 0`、`IPPROTO_ICMP 1`、`IPPROTO_TCP 6`、`IPPROTO_UDP 17`。
- 选项：`SOL_SOCKET 1` 层：`SO_REUSEADDR 2`、`SO_TYPE 3`、`SO_ERROR 4`、`SO_BROADCAST 6`、`SO_SNDBUF 7`、`SO_RCVBUF 8`、`SO_KEEPALIVE 9`、`SO_RCVTIMEO 20`、`SO_SNDTIMEO 21`；`IPPROTO_IP` 层：`IP_TTL 2`；`IPPROTO_TCP` 层：`TCP_NODELAY 1`。
- 标志：`MSG_PEEK 2`、`MSG_DONTWAIT 0x40`、`MSG_NOSIGNAL 0x4000`；`shutdown` 的 `SHUT_RD 0`、`SHUT_WR 1`、`SHUT_RDWR 2`；`SCM_RIGHTS 1`。
- 地址结构：

  ```c
  struct sockaddr_in { unsigned short sin_family; unsigned short sin_port; /* 网络字节序 */
                       unsigned int sin_addr; unsigned char sin_zero[8]; };   /* 16 字节 */
  struct sockaddr_un { unsigned short sun_family; char sun_path[108]; };
  ```

- 特殊地址：`INADDR_ANY = 0`、`INADDR_LOOPBACK = 127.0.0.1`（net-04 实现 loopback 接口 `lo`）。

## 4. 协议栈的行为约定

测试依赖下面这些行为，其余细节自定：

- ARP 缓存项至少保留 60 秒；收到发给本机的 ARP 请求必须应答。
- IPv4：TTL 默认 64；不要求分片与重组（MTU 1500，发送方保证不超过）。
- ICMP：回显请求/应答；作路由器时发送“目的不可达”和“超时”（traceroute 依赖它）。
- UDP：`sendto`/`recvfrom`，端口 0 时自动分配临时端口（49152–65535）。
- TCP：MSS 1460；初始拥塞窗口 10 个 MSS；最小 RTO 200 ms；Reno/NewReno 的快速重传与快速恢复；不要求窗口缩放、SACK、时间戳；TIME_WAIT 可以缩短到 2 秒。
- DNS：`gethostbyname` 发送 A 记录查询（UDP 53），超时 2 秒重试 3 次。

## 5. `/proc/net`（OneOS 自定格式，供系统监视器和实验脚本使用）

| 文件 | 每行内容 |
|---|---|
| `/proc/net/dev` | `接口名 rx_bytes rx_packets tx_bytes tx_packets` |
| `/proc/net/route` | `目的 掩码 网关 接口名`（点分十进制） |
| `/proc/net/tcpprobe` | `时间ms 本地端口 远端端口 cwnd ssthresh srtt_us`：每次 cwnd 变化记录一行（net-06 用它画拥塞窗口曲线） |
