# os/kernel

OneOS 内核。`kernel/` 下所有 `.c`、`.S`、`.s` 都会用 `$(XCC) --target baremetal` 编译，并用 `kernel/kernel.ld` 链接成 `build/os/kernel.elf`（os-01 由你写出这个链接脚本，只能用 docs/spec/tool-cli.md 里 one-ld 支持的子集）。

约束：只用 OneC 子集；不用内联汇编，系统寄存器访问放进 `.S` 文件；C 代码按 `KERNEL_FEATURES=int` 编译，不使用 FP/SIMD 寄存器（os-09 的上下文切换在汇编里保存向量状态）。建议的子目录：`arch/`（启动、异常向量、上下文切换）、`drivers/`（PL011、GIC、virtio 四种设备）、`mm/`、`proc/`、`fs/`、`net/`（TCP/IP 协议栈，网络线）。
