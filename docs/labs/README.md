# 实验讲义索引

每篇讲义的结构相同：目标、阅读、规格与接口、建议步骤、验收、思考题。学习顺序见 [roadmap.md](../roadmap.md)。本目录由 `tools/gen/gen_labs.py` 从 `tools/gen/labs/*.py` 生成，修改讲义请改数据文件后运行 `make labs-docs`。

## emu：C 模拟器 one-emu（17 个）

| 实验 | 标题 | 阶段 | 前置 |
|---|---|---|---|
| [emu-01](emu/emu-01.md) | 框架、物理内存、ELF 加载、提交日志 | 1 | — |
| [emu-02](emu/emu-02.md) | 整数 I：译码、数据处理、位掩码立即数、分支 | 1 | emu-01 |
| [emu-03](emu/emu-03.md) | 整数 II：访存、LDP/STP、独占与 LSE 原子、乘除 | 1 | emu-02 |
| [emu-04](emu/emu-04.md) | 半主机、签名测试、调试器、itrace/ftrace、QEMU 轨迹对拍 | 1 | emu-03 |
| [emu-05](emu/emu-05.md) | libemu 对拍库与 GDB 远程调试桩 | 1 | emu-04 |
| [emu-06](emu/emu-06.md) | 用户态模式：Linux 系统调用仿真 | 1 | emu-03 |
| [emu-07](emu/emu-07.md) | 异常级与系统寄存器 | 2 | emu-04 |
| [emu-08](emu/emu-08.md) | 平台外设：PL011、GICv2、通用定时器、PSCI | 2 | emu-07 |
| [emu-09](emu/emu-09.md) | MMU：VMSAv8-64 第一阶段地址转换 | 2 | emu-07 |
| [emu-10](emu/emu-10.md) | virtio-mmio 传输层与 virtio-blk | 2 | emu-08 |
| [emu-11](emu/emu-11.md) | 性能模型：cache、分支预测、顺序流水线时序 | 2 | emu-03 |
| [emu-12](emu/emu-12.md) | 标量浮点：FPCR/FPSR、舍入、NaN 规则 | 3 | emu-07 |
| [emu-13](emu/emu-13.md) | NEON（Advanced SIMD） | 3 | emu-12 |
| [emu-14](emu/emu-14.md) | SVE/SVE2：可伸缩向量 | 3 | emu-13 |
| [emu-15](emu/emu-15.md) | virtio-net 与网络后端：libslirp、netsim、pcap | 3 | emu-10 |
| [emu-16](emu/emu-16.md) | virtio-gpu、virtio-input、SDL2 窗口与 QMP | 4 | emu-10 |
| [emu-17](emu/emu-17.md) | 执行加速：译码缓存与基本块链接 | 4 | emu-14 |

## rtl：SystemVerilog 处理器 one-cpu（11 个）

| 实验 | 标题 | 阶段 | 前置 |
|---|---|---|---|
| [rtl-01](rtl/rtl-01.md) | Verilator 流程、波形与 ALU 随机测试 | 1 | — |
| [rtl-02](rtl/rtl-02.md) | 单周期 mini-A64 CPU | 1 | rtl-01、emu-02 |
| [rtl-03](rtl/rtl-03.md) | 整数 ISA 补全：位掩码译码、移位扩展、位域、条件选择、多周期除法 | 1 | rtl-02、emu-03 |
| [rtl-04](rtl/rtl-04.md) | 与 one-emu 锁步对拍 | 1 | rtl-03、emu-05 |
| [rtl-05](rtl/rtl-05.md) | 五级流水线：前递、冒险与冲刷 | 2 | rtl-04 |
| [rtl-06](rtl/rtl-06.md) | 分支预测：BTB、gshare、返回地址栈 | 2 | rtl-05 |
| [rtl-07](rtl/rtl-07.md) | 存储层次：总线、指令/数据 cache、MMIO | 2 | rtl-05 |
| [rtl-08](rtl/rtl-08.md) | 异常、系统寄存器、定时器中断、精确异常 | 2 | rtl-07、emu-07 |
| [rtl-09](rtl/rtl-09.md) | NEON 整数子集 | 3 | rtl-08、emu-13 |
| [rtl-10](rtl/rtl-10.md) | SVE2 整数子集：谓词寄存器与谓词化访存 | 3 | rtl-09、emu-14 |
| [rtl-11](rtl/rtl-11.md) | MMU：TLB 与硬件页表遍历，在 RTL 上启动 OneOS | 4 | rtl-10、emu-09、os-08 |

## os：OneOS 内核（14 个）

| 实验 | 标题 | 阶段 | 前置 |
|---|---|---|---|
| [os-01](os/os-01.md) | 启动、PL011 串口、printf/panic | 2 | — |
| [os-02](os/os-02.md) | 异常向量、GICv2、定时器时钟中断 | 2 | os-01 |
| [os-03](os/os-03.md) | 物理页分配与内核堆 | 2 | os-02 |
| [os-04](os/os-04.md) | 虚拟内存：高半区内核、用户地址空间、ASID | 2 | os-03、emu-09 |
| [os-05](os/os-05.md) | 进程、上下文切换、调度、锁 | 2 | os-04 |
| [os-06](os/os-06.md) | Linux ABI 系统调用与 ELF 加载 | 2 | os-05 |
| [os-07](os/os-07.md) | virtio-blk 驱动与带日志的文件系统 | 2 | os-06 |
| [os-08](os/os-08.md) | 用户态：init、shell、常用命令、usertests | 2 | os-07、tc-05 |
| [os-09](os/os-09.md) | FP/NEON/SVE 上下文：惰性陷入与按进程向量长度 | 3 | os-08、emu-14 |
| [os-10](os/os-10.md) | VFS 与伪文件系统：devfs、procfs、tmpfs、挂载 | 3 | os-08 |
| [os-11](os/os-11.md) | mmap 与共享内存 | 3 | os-10 |
| [os-12](os/os-12.md) | 信号、TTY 行规程与伪终端 | 3 | os-11 |
| [os-13](os/os-13.md) | I/O 多路复用与本地 IPC | 3 | os-12 |
| [os-14](os/os-14.md) | 图形与输入驱动：virtio-gpu、virtio-input | 4 | os-11 |

## net：计算机网络（8 个）

| 实验 | 标题 | 阶段 | 前置 |
|---|---|---|---|
| [net-01](net/net-01.md) | virtio-net 驱动、原始以太网帧、pcap 抓包 | 3 | os-07 |
| [net-02](net/net-02.md) | 以太网与 ARP | 3 | net-01 |
| [net-03](net/net-03.md) | IPv4 与 ICMP：路由表与 ping | 3 | net-02 |
| [net-04](net/net-04.md) | UDP 与套接字层、DHCP、DNS | 3 | net-03、os-13 |
| [net-05](net/net-05.md) | TCP（一）：状态机、连接管理与可靠传输 | 3 | net-04 |
| [net-06](net/net-06.md) | TCP（二）：流量控制与拥塞控制 | 3 | net-05 |
| [net-07](net/net-07.md) | 应用层：HTTP 服务器与客户端、事件驱动 | 3 | net-05 |
| [net-08](net/net-08.md) | 网络层路由：转发与距离向量路由 | 3 | net-03 |

## gui：图形桌面（7 个）

| 实验 | 标题 | 阶段 | 前置 |
|---|---|---|---|
| [gui-01](gui/gui-01.md) | 图形库：图元、alpha 混合、SIMD 位块传输、字体与中文 | 4 | os-14、tc-13 |
| [gui-02](gui/gui-02.md) | 窗口服务器：合成、窗口协议、焦点与拖动 | 4 | gui-01、os-13 |
| [gui-03](gui/gui-03.md) | 控件库与事件循环 | 4 | gui-02 |
| [gui-04](gui/gui-04.md) | 桌面外壳：壁纸、任务栏、启动器、窗口切换 | 4 | gui-03 |
| [gui-05](gui/gui-05.md) | 终端模拟器 | 4 | gui-03、os-12 |
| [gui-06](gui/gui-06.md) | 常用应用：文件管理器、编辑器、图片查看器、系统监视器 | 4 | gui-05、os-10 |
| [gui-07](gui/gui-07.md) | 联动演示：分形图、简易浏览器、小游戏 | 4 | gui-06、net-07、tc-13 |

## tc：仿 LLVM 编译工具链（14 个）

| 实验 | 标题 | 阶段 | 前置 |
|---|---|---|---|
| [tc-01](tc/tc-01.md) | Object 层：ELF 读写库、one-objdump、one-readelf | 1 | — |
| [tc-02](tc/tc-02.md) | 指令描述与 one-tblgen | 1 | tc-01 |
| [tc-03](tc/tc-03.md) | MC 层：one-mc（汇编器） | 1 | tc-02 |
| [tc-04](tc/tc-04.md) | one-ld（对应 lld/ELF）与 one-ar | 1 | tc-03 |
| [tc-05](tc/tc-05.md) | one-libc 与运行时 | 1 | tc-04 |
| [tc-06](tc/tc-06.md) | IR 核心：LLVM IR 解析、打印、Verifier 与 one-lli | 2 | tc-01 |
| [tc-07](tc/tc-07.md) | 前端 I：预处理、词法、语法分析与诊断（对应 clang Lex/Parse） | 2 | tc-06 |
| [tc-08](tc/tc-08.md) | 前端 II：类型系统、语义分析与 IR 生成（对应 clang Sema/CodeGen） | 2 | tc-07 |
| [tc-09](tc/tc-09.md) | 后端 I：朴素代码生成（对应 llc -O0 / FastISel） | 2 | tc-06 |
| [tc-10](tc/tc-10.md) | 中端优化（对应 opt 与新 Pass Manager） | 2 | tc-06 |
| [tc-11](tc/tc-11.md) | 后端 II：指令选择与寄存器分配 | 2 | tc-09、tc-10 |
| [tc-12](tc/tc-12.md) | 浮点与 SIMD 编码 | 3 | tc-11、tc-03 |
| [tc-13](tc/tc-13.md) | 向量化：ACLE intrinsics 与 SVE2 自动向量化 | 3 | tc-12 |
| [tc-14](tc/tc-14.md) | 驱动与自举（对应 clang driver） | 4 | tc-13、tc-05 |

## 里程碑

| 里程碑 | 含义 | 需要完成的实验 |
|---|---|---|
| M1 裸机 Hello | 参考工具链构建的裸机程序，在 QEMU 和 one-emu 上输出一致 | emu-01、emu-02、emu-03、emu-04 |
| M2 自研汇编与链接 | one-mc 加 one-ld 产出的程序能正常运行 | tc-01、tc-02、tc-03、tc-04 |
| M3 第一个内核 | OneOS 在 QEMU 和 one-emu 上启动，并能响应时钟中断 | emu-07、emu-08、os-01、os-02 |
| M4 自研编译器 | 经 one-cc、one-opt、one-llc 编译的 C 测试，运行结果与 clang 一致 | tc-06、tc-07、tc-08、tc-09、tc-10、tc-11 |
| M5 RTL 锁步对拍 | 流水线版 one-cpu 与 one-emu 逐指令一致 | emu-05、rtl-01、rtl-02、rtl-03、rtl-04、rtl-05 |
| M6 OneOS 用户态 | OneOS 能运行 shell，用户程序全部由自研工具链构建 | tc-05、os-03、os-04、os-05、os-06、os-07、os-08 |
| M7 联网 | OneOS 的 httpd 能被 Windows 浏览器访问，两个 OneOS 实例能通过 netsim 互通 | emu-15、net-01、net-02、net-03、net-04、net-05、net-06、net-07、net-08 |
| M8 SVE2 向量贯通 | one-cc 自动向量化的 SVE2 程序在 OneOS 上运行，向量长度从 128 扩展到 2048 | emu-12、emu-13、emu-14、tc-12、tc-13、os-09、rtl-09、rtl-10 |
| M9 图形桌面 | OneOS 启动进入图形桌面，终端、文件管理器、编辑器、系统监视器、浏览器、分形演示都能用 | emu-16、emu-17、os-10、os-11、os-12、os-13、os-14、gui-01、gui-02、gui-03、gui-04、gui-05、gui-06、gui-07 |
| M10 全栈闭环与自举 | 自研工具链构建整个 OneOS，在 one-emu 与 one-cpu 上启动，one-cc 在 OneOS 里自举 | tc-14、rtl-11 |
