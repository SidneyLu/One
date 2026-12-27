# One：Armv9 一体化系统课程仓库（自学版）

用一条指令集（Armv9-A 子集，含 FP/NEON/SVE2）把计算机体系结构、操作系统、计算机网络、编译原理串成一个可以自己从零实现的完整系统：

- 自研的 CPU：C 语言模拟器 `one-emu`（黄金模型）和 SystemVerilog 处理器 `one-cpu`；
- 自研的操作系统 OneOS：从启动代码一直做到 TCP/IP 协议栈和图形桌面；
- 自研的编译工具链：按 clang/LLVM 的分层实现前端、IR、优化器、后端、汇编器和链接器，最终自举；
- 每一层都有工业级参照物（QEMU、clang/LLVM、GNU binutils、Linux），测试的期望值全部由参照物给出。

这个仓库只提供**框架**：环境、构建、差分测试、跨组件规格、每个实验的讲义和测试。实验代码由你自己写。

```mermaid
flowchart LR
  cSrc["C 源码"] --> feSel{"前端: clang 或 one-cc"}
  feSel --> irText["LLVM IR 子集 .ll"]
  irText --> optSel{"中端: opt 或 one-opt"}
  optSel --> llcSel{"后端: llc 或 one-llc"}
  llcSel --> asmText[".s 汇编"]
  asmText --> mcSel{"汇编: llvm-mc 或 one-mc"}
  mcSel --> objFile["ELF64 .o"]
  objFile --> ldSel{"链接: ld.lld 或 one-ld"}
  ldSel --> exeFile["ELF64 可执行文件"]
  exeFile --> userRun{"qemu-aarch64 / one-emu 用户态 / OneOS"}
  kernelElf["OneOS 内核与桌面"] --> sysRun{"QEMU virt / one-emu / one-cpu"}
```

## 快速开始

在 Windows PowerShell 里（命令会被转发到 WSL 的 Ubuntu-22.04）：

```powershell
./one.ps1 setup            # 安装依赖：apt 包、新版 LLVM、Verilator 等（只需一次）
./one.ps1 doctor           # 环境自检
./one.ps1 cmake -G Ninja -S . -B build
./one.ps1 cmake --build build    # 构建所有组件（一开始都是占位程序）
./one.ps1 make status      # 查看 71 个实验和 10 个里程碑的进度
./one.ps1 make test LAB=emu-01
./one.ps1 make note LAB=emu-01   # 从模板生成学习笔记 notes/emu/emu-01.md
```

构建用 CMake（生成器是 Ninja），产物仍在 `build/`。`make all` 会做同一次配置和构建，实验讲义里的 `make test`、`make -C arch/rtl` 不用改。

也可以直接在 WSL 里执行：`sudo bash scripts/setup.sh --system && bash scripts/setup.sh --user`，之后用 `cmake --build build`。

从 [docs/roadmap.md](docs/roadmap.md) 开始读，它给出了四个学习阶段和每个实验的依赖关系；每个实验的讲义在 [docs/labs/](docs/labs/README.md)，跨组件的契约在 [docs/spec/](docs/spec/README.md)。

## 六条实验线

| 线 | 目录 | 实验数 | 内容 |
|---|---|---|---|
| emu | `arch/emu/` | 17 | C 模拟器：A64 整数、系统级、MMU、virtio、FP/NEON/SVE2、性能模型、执行加速 |
| rtl | `arch/rtl/` | 11 | SystemVerilog CPU：单周期、流水线、cache、异常、NEON/SVE2 整数、MMU |
| os | `os/kernel/` 等 | 14 | OneOS 内核：进程、虚存、文件系统、信号、PTY、IPC、图形与输入驱动 |
| net | `os/kernel/net/` 等 | 8 | 计算机网络：virtio-net、ARP、IP、TCP、HTTP、路由 |
| gui | `os/gui/` | 7 | 图形桌面：图形库、窗口服务器、控件库、桌面外壳、终端和应用 |
| tc | `toolchain/` | 14 | 仿 LLVM 工具链：Object、TableGen、MC、lld、IR、clang 前端、opt、llc、向量化、自举 |

## 替换开关

每个自研组件都可以单独换成参照物，所以任何一条线都能先借参考组件开工：

```make
FE_IMPL   ?= ref   # 前端   ref: clang      one: one-cc
OPT_IMPL  ?= ref   # 中端   ref: opt        one: one-opt
LLC_IMPL  ?= ref   # 后端   ref: llc        one: one-llc
MC_IMPL   ?= ref   # 汇编   ref: llvm-mc    one: one-mc
LD_IMPL   ?= ref   # 链接   ref: ld.lld     one: one-ld
LIBC_IMPL ?= ref   # C 库   ref: glibc      one: one-libc
PLATFORM  ?= qemu  # qemu | emu | rtl
USER_RUN  ?= qemu  # 用户态程序：qemu（qemu-aarch64）| emu（one-emu --user）
GUI       ?= off   # on: 打开显示和键鼠；off: 无头运行（测试默认）
NET       ?= user  # user: slirp 用户态 NAT；netsim: 多节点实验床；off
```

例如 `make test SUITE=cc FE_IMPL=one` 只把前端换成你自己的 one-cc，其余仍用 LLVM。

## 目录

```text
CMakeLists.txt  Makefile  one.ps1
cmake/                     构建模块（开关、xcc、实验命令）
mk/                        替换开关；Makefile 把它们传给 CMake
scripts/                   setup.sh、doctor.sh
docs/roadmap.md            学习路线
docs/spec/                 跨组件契约（平台、ISA 子集、ABI、系统调用、IR 子集、命令行……）
docs/labs/                 71 篇实验讲义与 labs.json
notes/                     你的学习笔记
arch/emu/  arch/rtl/       one-emu 与 one-cpu
os/                        OneOS：kernel/ user/ gui/ mkfs/
toolchain/                 lib/ target/ tools/ libc/
tests/                     测试与黄金数据
tools/                     onetest（测试运行器）、gen（生成器）、qemu-trace、netsim、guitest
```

## 约定

- 文档用中文，代码和标识符用英文。
- 占位程序会输出 `ONE_UNIMPLEMENTED` 并以退出码 99 结束，测试运行器把这类结果记为“待完成”而不是“失败”。
- 黄金数据（期望输出）全部由参照物生成，不要手改；需要重新生成时运行 `make golden`。
- 自举约束：编译器、内核、协议栈和 GUI 只用 OneC 子集（见 [docs/spec/onec.md](docs/spec/onec.md)），内核不用内联汇编。
