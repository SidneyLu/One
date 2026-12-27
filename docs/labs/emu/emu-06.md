# emu-06 用户态模式：Linux 系统调用仿真

> C 模拟器 one-emu · 阶段一：ISA 与工具底座 · 前置：[emu-03](../emu/emu-03.md)

## 目标

- 实现 `one-emu --user`：加载 Linux 静态可执行文件，在 EL0 运行
- 按 abi.md §5 构造进程初始栈（argc/argv/envp/auxv）
- 仿真 syscalls.md 中标为 emu 的系统调用，文件类调用转发给宿主

## 阅读

- docs/spec/abi.md §5、docs/spec/syscalls.md
- QEMU linux-user 的 `loader_build_argptr`（构造初始栈）
- 《程序员的自我修养》或 Linkers and Loaders 中关于进程启动的章节

## 规格与接口

- 用户程序基址 0x400000，栈放在高地址；SVC #0 进入仿真
- brk/mmap 在模拟器自己的地址空间里管理，不需要 MMU
- 退出码为程序的退出码；被信号杀死为 128 + 信号号

## 建议步骤

1. 把加载器扩展到 p_vaddr，并建立一个“用户态平坦地址空间”
2. 构造初始栈，特别注意 AT_RANDOM 和 16 字节对齐
3. 按调用号实现 read/write/openat/close/exit/brk/mmap/… 的转发
4. 跑 `tests/emu/user`；这些程序也在 qemu-aarch64 上跑过，期望输出由它生成

## 验收

```sh
make test LAB=emu-06
```

运行以下测试：

- `tests/emu/user`，开关 `USER_RUN=emu`

## 思考题

- 为什么 glibc 静态程序启动时会调用 set_tid_address 和 rseq？返回 -ENOSYS 为什么没关系？
- 用户态仿真和系统态仿真分别需要实现哪些东西？哪种更适合测试编译器？

## 笔记

`make note LAB=emu-06` 生成 [notes/emu/emu-06.md](../../../notes/emu/emu-06.md)。
