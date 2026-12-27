# 学习路线

六条实验线、71 个主线实验、10 个里程碑。每条线都可以借助参照物先开工：例如在 one-emu 还不存在时，用 QEMU 开发 OneOS；在 one-cc 还不存在时，用 clang 编译 one-libc。所以下面的四个阶段只是推荐的节奏，不是硬性顺序；真正的依赖关系写在每篇讲义的“前置”里。

## 怎样做一个实验

1. 读讲义 `docs/labs/<线>/<实验>.md`，以及它引用的规格（`docs/spec/`）。
2. `make test LAB=<实验>`：一开始全部显示 TODO（待完成），因为相关组件还是占位程序。
3. 实现、调试。CPU 相关的问题用 `tools/qemu-trace` 找第一条出错的指令；工具链的问题把那一级换回参照物（例如 `MC_IMPL=ref`）来缩小范围。
4. 测试全部通过后，`make note LAB=<实验>` 记录笔记，`make status` 查看总进度。

## 四个阶段

```mermaid
flowchart LR
  P1["阶段一：ISA 与工具底座"] --> P2["阶段二：内核与编译器"]
  P2 --> P3["阶段三：向量、系统服务与网络"]
  P3 --> P4["阶段四：桌面与闭环"]
```

### 阶段一：ISA 与工具底座

- emu-01–06：模拟器从取指循环到全部整数指令、轨迹对拍、对拍库、用户态模式。
- tc-01–05：ELF 库与 objdump、TableGen、汇编器、链接器、C 库。
- rtl-01–04：Verilator 流程、单周期 CPU、整数指令、与 one-emu 锁步对拍。
- 达成 M1 裸机 Hello、M2 自研汇编与链接、M5 的前半部分。

### 阶段二：内核与编译器

- emu-07–11：异常、外设、MMU、virtio、性能模型。
- os-01–08：从启动代码到 shell。
- tc-06–11：IR、前端、后端、优化、寄存器分配。
- rtl-05–08：流水线、分支预测、cache、异常。
- 达成 M3 第一个内核、M4 自研编译器、M5 RTL 锁步对拍、M6 OneOS 用户态。

### 阶段三：向量、系统服务与网络

- emu-12–15：浮点、NEON、SVE2、网卡。
- os-09–13：向量上下文、VFS、mmap、信号与终端、多路复用与本地 IPC。
- net-01–08：从网卡驱动到 TCP、HTTP 和路由。
- tc-12–13：浮点与 SIMD、向量化。
- rtl-09–10：NEON 与 SVE2 整数子集。
- 达成 M7 联网、M8 SVE2 向量贯通。

### 阶段四：桌面与闭环

- emu-16–17：显卡与输入设备、执行加速。
- os-14：图形与输入驱动。
- gui-01–07：图形库、窗口服务器、控件、桌面、终端、应用、演示。
- tc-14：驱动与自举。
- rtl-11：MMU，在 RTL 上启动 OneOS。
- 达成 M9 图形桌面、M10 全栈闭环与自举。

## 线与线之间的关键依赖

```mermaid
flowchart TD
  emu04["emu-04 轨迹对拍"] --> emu05["emu-05 对拍库"]
  emu05 --> rtl04["rtl-04 RTL 锁步"]
  emu07["emu-07 异常"] --> os02["os-02 中断"]
  emu09["emu-09 MMU"] --> os04["os-04 虚拟内存"]
  tc05["tc-05 one-libc"] --> os08["os-08 用户态"]
  os13["os-13 多路复用与 IPC"] --> net04["net-04 套接字"]
  os13 --> gui02["gui-02 窗口服务器"]
  emu14["emu-14 SVE2"] --> os09["os-09 向量上下文"]
  tc13["tc-13 向量化"] --> gui07["gui-07 分形演示"]
  net07["net-07 HTTP"] --> gui07
  os08 --> rtl11["rtl-11 RTL 上启动 OneOS"]
  tc13 --> tc14["tc-14 自举"]
```

## 里程碑

| 里程碑 | 含义 |
|---|---|
| M1 裸机 Hello | 参考工具链构建的裸机程序，在 QEMU 和 one-emu 上输出一致 |
| M2 自研汇编与链接 | one-mc 加 one-ld 产出的程序能正常运行 |
| M3 第一个内核 | OneOS 在 QEMU 和 one-emu 上启动，并能响应时钟中断 |
| M4 自研编译器 | 经 one-cc、one-opt、one-llc 编译的 C 测试，运行结果与 clang 一致 |
| M5 RTL 锁步对拍 | 流水线版 one-cpu 与 one-emu 逐指令一致 |
| M6 OneOS 用户态 | OneOS 能运行 shell，用户程序全部由自研工具链构建 |
| M7 联网 | OneOS 的 httpd 能被 Windows 浏览器访问，两个 OneOS 实例能通过 netsim 互通 |
| M8 SVE2 向量贯通 | one-cc 自动向量化的 SVE2 程序在 OneOS 上运行，向量长度从 128 扩展到 2048 |
| M9 图形桌面 | OneOS 启动进入图形桌面，终端、文件管理器、编辑器、系统监视器、浏览器、分形演示都能用 |
| M10 全栈闭环与自举 | 自研工具链构建整个 OneOS，在 one-emu 与 one-cpu 上启动，one-cc 在 OneOS 里自举 |

每个里程碑需要哪些实验见 [labs/README.md](labs/README.md)；`make status` 会自动判断是否达成。

## 借参照物并行推进的例子

- **先写 OneOS，后写模拟器**：`make run`（`PLATFORM=qemu`）在 QEMU 上开发内核；模拟器做到 emu-08 之后，`make run PLATFORM=emu` 就能在自己的 CPU 上启动同一个内核。
- **先写后端，后写前端**：tests/ir/llc 中的 IR 由 clang 生成，`make test LAB=tc-09` 只把后端换成 one-llc。
- **只换一级**：`make test SUITE=cc FE_IMPL=one` 用你的前端加 LLVM 的其余阶段；`make test SUITE=cc LLC_IMPL=one` 用 clang 的前端加你的后端。
- **定位问题**：同一组测试在 `FE_IMPL=one` 下失败、在 `FE_IMPL=ref` 下通过，问题就在前端。

## 阅读清单

**规范与手册**

- Arm Architecture Reference Manual for A-profile architecture（DDI 0487）；Arm 的 Learn the architecture 系列（Exception model、Memory management、Generic Timer、SVE/SVE2 介绍）
- AAPCS64、ELF for the Arm 64-bit Architecture、Semihosting（github.com/ARM-software/abi-aa）
- ARM GIC Architecture Specification v2（IHI 0048）、PL011 TRM（DDI 0183）、PSCI（DEN 0022）
- OASIS VIRTIO 1.2
- LLVM Language Reference、TableGen 文档、Writing an LLVM Backend、Clang CFE Internals Manual、lld 文档
- RFC 791/792/768/826/2131/1035/9293/5681/6582/9112/2453

**书**

- Patterson & Hennessy，《计算机组成与设计：ARM 版》（LEGv8 是 A64 的子集）
- Hennessy & Patterson，《计算机体系结构：量化研究方法》
- Harris & Harris，《数字设计和计算机体系结构：ARM 版》
- Arpaci-Dusseau，《操作系统导论》（OSTEP）；MIT xv6 book
- Stevens，《UNIX 环境高级编程》《TCP/IP 详解 卷一》；Kerrisk，The Linux Programming Interface
- Kurose & Ross，《计算机网络：自顶向下方法》
- Cooper & Torczon，《编译器设计》；Rastello 等，SSA-based Compiler Design；Levine，《链接器和加载器》

**可以对照阅读的源码**

- QEMU target/arm（指令语义的参照实现）、hw/arm/virt.c（平台）
- xv6-riscv（内核结构）、Linux arch/arm64（异常、SVE 上下文、信号帧）
- LLVM：llvm/lib/{IR,AsmParser,Transforms,CodeGen,MC,Object,TableGen}、llvm/lib/Target/AArch64、clang/lib/{Lex,Parse,Sema,CodeGen,Driver}、lld/ELF
- chibicc（一个按提交逐步长大的 C 编译器）、musl libc
- NJU ICS PA 与“一生一芯”的讲义（模拟器、对拍、Verilator 的实践经验）
