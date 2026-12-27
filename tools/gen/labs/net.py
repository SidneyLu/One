# Lab data: computer networking (OneOS network stack and tools). Rendered by tools/gen/gen_labs.py.


def T(suite, filter=None, **knobs):
    t = {"suite": suite}
    if filter:
        t["filter"] = filter
    if knobs:
        t["knobs"] = knobs
    return t


SCEN = "网络场景（`tests/net/scenarios/*.json`）在 OneOS 里执行命令，并配合宿主一侧的动作（HTTP 服务、TCP 连接）或 netsim 拓扑；格式见 tests/net/README.md。场景用到的命令与输出格式写在本讲义的规格中。"

LABS = [
    dict(
        id="net-01", title="virtio-net 驱动、原始以太网帧、pcap 抓包", phase=3, pre=["os-07"],
        goal=["复用 virtio 驱动框架，写 virtio-net 驱动（收发队列、MAC）", "在内核里建立网络接口抽象（if0、lo）和收发路径",
              "学会用 pcap 和 Wireshark/tcpdump 观察帧"],
        read=["VIRTIO 1.2 §5.1", "Computer Networking: A Top-Down Approach 第 6 章（链路层）", "docs/spec/net.md"],
        spec=["网卡就绪后打印 `[net] if0 up mac 52:54:00:12:34:56`（oneos-contract.md §1）", "接收队列预先放满缓冲区，收到帧后在中断中取出、重新补充",
              "QEMU 抓包：`make run` 时加 `-object filter-dump,id=f0,netdev=n0,file=x.pcap`；one-emu 用 `--pcap`"],
        steps=["初始化 virtio-net 设备，读出 MAC", "实现发送：加 12 字节 virtio_net_hdr", "实现接收与中断处理", "把收到的帧按以太类型分发给上层（先打印出来）"],
        tests=[T("os/boot", r"net_if0")], accept="启动日志行见 docs/spec/oneos-contract.md §1。",
        think=["为什么接收缓冲区要预先放进队列？", "以太网帧的最小长度是多少？短帧要怎么处理？"]),
    dict(
        id="net-02", title="以太网与 ARP", phase=3, pre=["net-01"],
        goal=["实现以太网帧的解析与构造", "实现 ARP：请求、应答、缓存与超时，以及发送时的地址解析等待队列"],
        read=["RFC 826（ARP）", "TCP/IP Illustrated Vol. 1 第 4 章"],
        spec=["启动时解析网关地址并打印 `[net] gateway 10.0.2.2 is 52:55:0a:00:02:02`", "ARP 缓存项至少保留 60 秒；收到发给本机的请求必须应答",
              "`/proc/net/arp` 或 `arp` 命令显示缓存（格式自定）"],
        steps=["实现 ARP 报文的收发", "实现缓存与过期", "发送 IP 包前查缓存，未命中时挂起并发请求"],
        tests=[T("os/boot", r"net_arp")], accept="启动日志行见 docs/spec/oneos-contract.md §1。",
        think=["免费 ARP（gratuitous ARP）有什么用？", "ARP 欺骗是怎么回事？"]),
    dict(
        id="net-03", title="IPv4 与 ICMP：路由表与 ping", phase=3, pre=["net-02"],
        goal=["实现 IPv4 收发、首部校验和与按最长前缀匹配的路由表", "实现 ICMP 回显与 ping 命令", "实现 loopback 接口"],
        read=["RFC 791（IP）、RFC 792（ICMP）", "Computer Networking: A Top-Down Approach 第 4 章"],
        spec=["`ping [-c N] 地址`：每个回复打印一行，结束时打印 `N packets transmitted, M received`", "SOCK_RAW + IPPROTO_ICMP 的套接字（net.md §3），ping 用它实现",
              "`ifconfig` 显示接口与地址（格式自定），`route` 显示路由表"],
        steps=["实现 IP 输入：校验、按目的地址交付或丢弃", "实现 IP 输出：查路由、ARP、发送", "实现 ICMP 回显请求/应答", "实现 raw socket 与 ping"],
        tests=[T("net/scenarios", r"ping")], accept=SCEN,
        think=["校验和为什么用反码求和？", "最长前缀匹配可以用什么数据结构加速？"]),
    dict(
        id="net-04", title="UDP 与套接字层、DHCP、DNS", phase=3, pre=["net-03", "os-13"],
        goal=["实现套接字层（Linux socket ABI 子集）与 UDP", "写 DHCP 客户端（启动时获取地址）和 DNS 解析（one-libc 的 gethostbyname）"],
        read=["RFC 768（UDP）、RFC 2131（DHCP）、RFC 1035（DNS）", "The Linux Programming Interface 第 56–59 章"],
        spec=["`/etc/net.conf` 为 `dhcp` 时获取地址并打印 `[net] dhcp if0 10.0.2.15/24`", "`host 名字` 打印 `名字 has address a.b.c.d`",
              "UDP 测试程序（tests/net/prog）在 Linux 上验证过，只用 libc.md 中的接口"],
        steps=["实现 socket/bind/connect/sendto/recvfrom 与端口表", "实现 UDP 收发与临时端口分配", "实现 DHCP 的 DISCOVER/OFFER/REQUEST/ACK", "实现 DNS 查询与 host 命令"],
        tests=[T("os/boot", r"net_dhcp"), T("net/prog", r"udp"), T("net/scenarios", r"dns")], accept=SCEN,
        think=["DHCP 在拿到地址之前用什么源地址发包？", "为什么 DNS 通常用 UDP 而不是 TCP？"]),
    dict(
        id="net-05", title="TCP（一）：状态机、连接管理与可靠传输", phase=3, pre=["net-04"],
        goal=["实现 TCP 状态机、三次握手与四次挥手", "实现序号、确认、超时重传、乱序重组与接收窗口", "实现 listen/accept/connect/send/recv/shutdown"],
        read=["RFC 9293（TCP）", "TCP/IP Illustrated Vol. 1 第 12–14 章", "Stanford CS144 的实验讲义（思路相通）"],
        spec=["`echod 端口 [次数]`：TCP 回显服务器，处理指定次数的连接后退出", "MSS 1460；最小 RTO 200 ms；TIME_WAIT 可以缩短到 2 秒（net.md §4）"],
        steps=["实现 TCB 与状态迁移", "实现发送缓冲、重传定时器与 RTT 估计", "实现接收缓冲与乱序段重组", "实现套接字接口与 echod", "跑 TCP 测试"],
        tests=[T("net/prog", r"tcp"), T("net/scenarios", r"tcp_host")], accept=SCEN,
        think=["为什么需要 TIME_WAIT？", "Karn 算法解决了 RTT 估计的什么问题？"]),
    dict(
        id="net-06", title="TCP（二）：流量控制与拥塞控制", phase=3, pre=["net-05"],
        goal=["实现滑动窗口流量控制与零窗口探测", "实现 Reno/NewReno：慢启动、拥塞避免、快速重传与快速恢复（CUBIC 选做）",
              "在 netsim 中注入丢包和时延，记录并画出拥塞窗口曲线"],
        read=["RFC 5681（拥塞控制）、RFC 6582（NewReno）", "Computer Networking: A Top-Down Approach 第 3.6、3.7 节"],
        spec=["每次 cwnd 变化向 `/proc/net/tcpprobe` 记录一行（net.md §5）", "`tcpsend 地址 端口 字节数` 与 `tcprecv 端口`：传输随机数据，结束时打印字节数和校验和"],
        steps=["实现窗口更新与持续定时器", "实现拥塞状态机", "写 tcpsend/tcprecv", "在有损拓扑中传输并检查校验和", "把 tcpprobe 数据画成曲线（宿主上用任意工具）"],
        tests=[T("net/scenarios", r"tcp_lossy")], accept=SCEN,
        think=["快速恢复期间为什么要“膨胀”拥塞窗口？", "高时延带宽积的链路上 Reno 有什么问题？"]),
    dict(
        id="net-07", title="应用层：HTTP 服务器与客户端、事件驱动", phase=3, pre=["net-05"],
        goal=["写基于 epoll 的事件驱动 HTTP/1.1 服务器 httpd（静态文件）", "写 HTTP 客户端 wget，以及 nc、traceroute 等工具",
              "从 Windows 浏览器访问 OneOS 上的网页（M7）"],
        read=["RFC 9112（HTTP/1.1）", "The C10K problem（Dan Kegel）"],
        spec=["`httpd [端口] [目录]`：默认 80 与 /www", "`wget [-O 文件] URL`：保存到文件或输出到 stdout，打印状态码", "`traceroute 地址`：逐跳打印路由器地址"],
        steps=["写 httpd：监听、epoll 循环、解析请求、发送文件", "写 wget：解析 URL、DNS、发送请求、读取响应", "写 traceroute（UDP + ICMP 超时）",
               "`make run` 后在浏览器打开 http://localhost:8080/"],
        tests=[T("net/scenarios", r"http|wget")], accept=SCEN,
        think=["HTTP 持久连接需要服务器做什么？", "事件驱动服务器与“每连接一个进程”相比的优缺点？"]),
    dict(
        id="net-08", title="网络层路由：转发与距离向量路由", phase=3, pre=["net-03"],
        goal=["让 OneOS 作为路由器：IP 转发、TTL 递减、ICMP 差错报文", "写距离向量路由守护进程 ripd，在多路由器拓扑中收敛",
              "在 netsim 中搭建多节点拓扑做实验"],
        read=["RFC 2453（RIP v2）", "Computer Networking: A Top-Down Approach 第 5 章（路由算法）", "docs/spec/net.md §2（netsim）"],
        spec=["`/etc/net.conf` 中 `forward on` 打开转发；接口地址由 netsim 写入", "`ripd`：每 5 秒广播路由表，`route` 显示学到的路由（标记来源）"],
        steps=["实现多接口与转发路径", "实现 TTL 超时与目的不可达", "写 ripd（水平分割、毒性逆转）", "跑路由场景，观察链路断开后的重新收敛"],
        tests=[T("net/scenarios", r"route|rip|traceroute")], accept=SCEN,
        think=["“计数到无穷”问题是怎么产生的？毒性逆转能完全解决吗？", "链路状态路由与距离向量路由的取舍？"]),
]
