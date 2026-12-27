# 跨组件规格

这里的每份文档都是**契约**：六条实验线之间只通过这些边界交互，测试也只检查这些边界。边界之内（解码器怎么写、IR 的内存结构、窗口协议、协议栈怎么组织）由你自己设计。

| 文档 | 约定的内容 | 谁实现 / 谁依赖 |
|---|---|---|
| [platform.md](platform.md) | One-virt 平台：内存映射、复位状态、GIC、定时器、半主机、PSCI、virtio 槽位 | one-emu、one-cpu、OneOS |
| [isa-subset.md](isa-subset.md) | Armv9-A 子集与特性标签（mini/int/sys/fp/neon/sve2） | one-emu、one-cpu、one-mc、one-llc |
| [abi.md](abi.md) | AAPCS64、数据模型、ELF 约定与重定位、进程初始栈 | 工具链、one-libc、OneOS |
| [syscalls.md](syscalls.md) | Linux AArch64 系统调用子集与错误码 | OneOS、one-libc、one-emu 用户态 |
| [libc.md](libc.md) | one-libc 必须提供的头文件与函数 | one-libc、所有用户程序 |
| [onec.md](onec.md) | OneC 语言（C 子集）与自举编码约束 | one-cc，以及所有要被 one-cc 编译的代码 |
| [llvm-ir-subset.md](llvm-ir-subset.md) | 工具链各阶段之间的 LLVM IR 文本子集 | one-cc、one-opt、one-llc、one-lli |
| [tool-cli.md](tool-cli.md) | 每个工具的命令行（兼容对应 LLVM 工具的常用选项） | 所有 one-* 工具、one-emu、one-cpu-sim、mkfs |
| [net.md](net.md) | 网络地址规划、端口转发、netsim 拓扑格式、socket ABI | OneOS 网络栈、one-emu、netsim |
| [qmp.md](qmp.md) | QMP 子集（截图、注入键鼠） | one-emu、guitest |
| [oneos-contract.md](oneos-contract.md) | 启动日志、shell 行为、测试镜像 | OneOS、测试运行器 |
| [gui-test-hooks.md](gui-test-hooks.md) | 测试模式下桌面写到串口的钩子与场景脚本格式 | OneOS 桌面、guitest |
| [difftest.md](difftest.md) | 提交日志格式、one_emu.h、自检测试约定、锁步对拍协议 | one-emu、one-cpu、qemu-trace |
| [rtl-interface.md](rtl-interface.md) | RTL 顶层端口与 DPI-C 接口 | one-cpu、Verilator 测试平台 |

规格中的“必须”是测试会检查的内容，“建议”是为了让后续实验更顺利的做法。规格与 QEMU 行为冲突时，以 QEMU 为准并修正规格。
