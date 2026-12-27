# Lab data: OneOS kernel. Rendered by tools/gen/gen_labs.py.


def T(suite, filter=None, **knobs):
    t = {"suite": suite}
    if filter:
        t["filter"] = filter
    if knobs:
        t["knobs"] = knobs
    return t


BOOT_LOG = "启动日志行见 docs/spec/oneos-contract.md §1；`make test LAB=…` 在 QEMU 上启动内核并等待这一行，加上 `PLATFORM=emu` 就在 one-emu 上验证。"

LABS = [
    dict(
        id="os-01", title="启动、PL011 串口、printf/panic", phase=2, pre=[],
        goal=["写出能在 QEMU virt 上启动的内核：入口汇编、栈、清 BSS、跳到 C", "实现 PL011 驱动、内核 printf 和带调用栈回溯的 panic",
              "写链接脚本，让 `make os` 产出 `build/os/kernel.elf`"],
        read=["docs/spec/platform.md §2、§3、§8.1，docs/spec/oneos-contract.md", "xv6 book 第 1、2 章（思路相通，xv6 是 RISC-V 版本）",
              "Arm Learn the architecture：Bare-metal boot code for Armv8-A"],
        spec=["内核链接在物理地址 0x4008_0000（os-04 再迁到高半区），入口 `_start`，进入时处于 EL1、MMU 关闭",
              "C 代码只用 OneC，按 `KERNEL_FEATURES=int` 编译；系统寄存器访问写在 `.S` 文件里", "启动后打印 `OneOS booting`（契约 §1）",
              "链接脚本只能用 one-ld 支持的子集（tool-cli.md §7）"],
        steps=["写 `kernel/arch/entry.S`：设置 SP、清 BSS、`bl kmain`", "写 `kernel/kernel.ld`", "写 PL011 的输出函数和一个支持 %d %x %s %p 的 printf",
               "写 panic：打印信息，沿 X29 帧链回溯调用栈", "`make os && make run` 在 QEMU 中看到输出，再用 `make run PLATFORM=emu` 在 one-emu 上运行"],
        tests=[T("os/boot", r"banner")], accept=BOOT_LOG,
        think=["为什么入口必须用汇编写？C 代码运行之前至少要准备好什么？", "链接地址与加载地址不同时，入口代码要注意什么？"]),
    dict(
        id="os-02", title="异常向量、GICv2、定时器时钟中断", phase=2, pre=["os-01"],
        goal=["建立 EL1 异常向量表与陷阱帧，处理同步异常（打印 ESR 并 panic）", "写 GICv2 驱动，打开 EL1 物理定时器中断（PPI 30），实现周期性时钟 tick"],
        read=["Arm ARM D1（异常）", "GICv2 架构规范（IHI 0048B）第 4 章", "Arm Learn the architecture：Generic Timer"],
        spec=["向量表 2KB 对齐，写入 VBAR_EL1", "定时器 100 Hz；处理完前 3 次中断后打印 `[irq] timer ok`"],
        steps=["在 `.S` 中写向量表，每个入口保存全部通用寄存器到陷阱帧后调用 C 分派函数", "解析 ESR_EL1，区分 SVC、中止和未定义指令",
               "初始化 GICD/GICC，使能 INTID 30", "设置 CNTP_TVAL/CTL，在中断中重装定时器"],
        tests=[T("os/boot", r"timer")], accept=BOOT_LOG,
        think=["为什么中断处理期间 DAIF.I 会被自动置位？", "GICC_EOIR 写早了或写晚了会怎样？"]),
    dict(
        id="os-03", title="物理页分配与内核堆", phase=2, pre=["os-02"],
        goal=["管理 RAM 中内核之外的物理页：空闲链表或伙伴系统", "实现 kmalloc/kfree（按大小分级的 slab 或简单分配器）"],
        read=["OSTEP 第 17 章（空闲空间管理）", "xv6 book 第 3 章（kalloc）"],
        spec=["初始化完成后打印 `[mm] <N> MiB free`"],
        steps=["从链接脚本导出内核结束地址，把之后到 RAM 末尾的页放入空闲结构", "实现分配、释放和简单的统计", "在其上实现 kmalloc"],
        tests=[T("os/boot", r"mm")], accept=BOOT_LOG,
        think=["伙伴系统相比空闲链表的优势是什么？", "内核为什么常常需要物理上连续的多页？"]),
    dict(
        id="os-04", title="虚拟内存：高半区内核、用户地址空间、ASID", phase=2, pre=["os-03", "emu-09"],
        goal=["打开 MMU：内核映射到 TTBR1 高半区，用户空间用 TTBR0", "实现页表的建立、映射、拷贝与释放，以及 copyin/copyout",
              "用 ASID 避免进程切换时刷新整个 TLB"],
        read=["Arm Learn the architecture：AArch64 memory management", "OSTEP 第 18–20 章", "xv6 book 第 3 章"],
        spec=["内核虚拟地址 = 物理地址 + 0xFFFF_0000_0000_0000（建议）", "打开 MMU 之后打印 `[vm] paging on`",
              "每次修改页表后按架构要求执行 DSB、TLBI、ISB"],
        steps=["在启动早期用恒等映射加高半区映射打开 MMU，再跳到高半区", "设置 MAIR（普通内存/设备内存）、TCR、TTBR1",
               "写 `walk/map/unmap` 等页表操作", "为用户进程准备 TTBR0 页表，实现 copyin/copyout 并检查用户指针"],
        tests=[T("os/boot", r"vm")], accept=BOOT_LOG,
        think=["打开 MMU 的那条指令之后，下一条指令的地址是怎么被翻译的？", "设备内存为什么必须用 Device-nGnRE 属性映射？"]),
    dict(
        id="os-05", title="进程、上下文切换、调度、锁", phase=2, pre=["os-04"],
        goal=["实现进程结构、内核栈、上下文切换（汇编）和轮转调度", "实现第一个用户进程、fork/exit/wait、sleep/wakeup 与自旋锁",
              "实现 clone（fork 语义）、wait4、getpid、nanosleep 等系统调用"],
        read=["OSTEP 第 4–9 章", "xv6 book 第 7 章（调度）"],
        spec=["第一个用户进程开始运行时打印 `[proc] init started`", "上下文切换只需保存被调用者保存的寄存器 X19–X29、X30 和 SP"],
        steps=["写 `swtch.S`", "实现调度循环与定时器抢占", "实现从内核返回用户态（ERET 到 EL0）",
               "实现 fork（复制地址空间）、exit、wait", "用关中断的自旋锁保护共享数据"],
        tests=[T("os/boot", r"proc")], accept=BOOT_LOG,
        think=["为什么上下文切换不需要保存调用者保存的寄存器？", "单核下自旋锁为什么还要关中断？"]),
    dict(
        id="os-06", title="Linux ABI 系统调用与 ELF 加载", phase=2, pre=["os-05"],
        goal=["按 syscalls.md 实现系统调用分派与参数检查", "实现 execve：加载静态 ELF，按 abi.md §5 构造初始栈",
              "让自研工具链（或参考工具链）编出的 `/init` 在 OneOS 上运行"],
        read=["docs/spec/syscalls.md 与 abi.md §5", "Linux 源码 fs/binfmt_elf.c 中静态程序的部分"],
        spec=["文件系统就绪前，`/init` 可以用 `.incbin` 嵌在内核镜像里", "`/init` 启动后打印 `init: hello from user space`（契约 §1）",
              "未实现的调用号返回 -ENOSYS"],
        steps=["实现 SVC 分派表", "实现 ELF 加载与初始栈构造", "实现 write(1) 到控制台、exit、brk", "把 os/user 中的 init 嵌进内核运行"],
        tests=[T("os/boot", r"exec")], accept=BOOT_LOG,
        think=["为什么 OneOS 选择 Linux 的系统调用号而不是自己定义？", "AT_RANDOM 是给谁用的？"]),
    dict(
        id="os-07", title="virtio-blk 驱动与带日志的文件系统", phase=2, pre=["os-06"],
        goal=["写 virtio-blk 驱动（驱动端 virtqueue）", "实现块缓存、日志（崩溃一致性）、inode、目录与路径解析、文件描述符",
              "写宿主工具 mkfs，把 build/os/rootfs 打包成镜像"],
        read=["VIRTIO 1.2 §2、§4.2、§5.2", "xv6 book 第 8 章（文件系统）", "OSTEP 第 39–42 章"],
        spec=["根文件系统挂载后打印 `[fs] root mounted`", "mkfs 命令行：`mkfs -o fs.img --size 64M <目录>`，支持 `--version`（tool-cli.md §11）"],
        steps=["实现 virtio 驱动框架（以后的 net/gpu/input 复用）", "实现块设备读写与块缓存", "照 xv6 实现日志层与 inode 层",
               "实现 open/read/write/close/mkdir/unlink/getdents64/fstat", "写 mkfs"],
        tests=[T("os/boot", r"fs")], accept=BOOT_LOG,
        think=["日志层如何保证“写到一半断电”后文件系统仍然一致？", "为什么块缓存需要引用计数和睡眠锁？"]),
    dict(
        id="os-08", title="用户态：init、shell、常用命令、usertests", phase=2, pre=["os-07", "tc-05"],
        goal=["写 init 和满足契约的 shell（提示符、`;`、`cd`、`$?`、管道、重定向）", "写常用命令：ls、cat、echo、mkdir、rm、wc、grep、kill、ps",
              "跑通 tests/os 中的进程与文件测试"],
        read=["docs/spec/oneos-contract.md §2", "xv6 的 sh.c", "Advanced Programming in the UNIX Environment 第 8 章"],
        spec=["shell 的行为必须满足契约 §2，测试运行器靠它在 OneOS 里执行命令", "用户程序链接 one-libc（tc-05），由 `make os` 安装到镜像的 /bin"],
        steps=["写 init：挂载、设置环境、启动 shell", "写 shell 的解析与执行（fork + execve + wait）", "实现 pipe2、dup3 和重定向",
               "写常用命令", "跑 `make test LAB=os-08`"],
        tests=[T("os/proc"), T("os/fs")],
        think=["shell 实现管道时，为什么要关闭不用的管道端？", "`cd` 为什么必须是内建命令？"]),
    dict(
        id="os-09", title="FP/NEON/SVE 上下文：惰性陷入与按进程向量长度", phase=3, pre=["os-08", "emu-14"],
        goal=["用 CPACR_EL1 实现首次使用时陷入的惰性 FP/SIMD 上下文切换", "保存与恢复 SVE 状态（Z、P、FFR），支持 prctl 设置每个进程的向量长度"],
        read=["Linux 文档 Documentation/arch/arm64/sve.rst", "Arm ARM 中 CPACR_EL1 与 ZCR_EL1"],
        spec=["就绪后打印 `[fpu] lazy switching on, max vl <N>`", "`prctl(PR_SVE_SET_VL, 字节数)` 返回实际设置的向量长度",
               "保存 SVE 状态用 `str z0, [x0, #0, mul vl]` 这类指令，写在 `.S` 里"],
        steps=["默认关闭 FP/SVE 访问；在 EC = 0x07/0x19 的陷入中为当前进程分配并恢复状态", "切换进程时只保存“拥有者”的状态",
               "实现 PR_SVE_SET_VL/GET_VL", "跑 tests/os/simd（在 Linux 上验证过的程序）"],
        tests=[T("os/boot", r"fpu"), T("os/simd")],
        think=["惰性切换在什么情况下反而更慢？", "向量长度可变时，信号帧的大小怎么确定？"]),
    dict(
        id="os-10", title="VFS 与伪文件系统：devfs、procfs、tmpfs、挂载", phase=3, pre=["os-08"],
        goal=["在文件系统之上加一层 VFS：vnode 操作表与挂载表", "实现 devfs（/dev/console、null、zero 等）、procfs（进程与系统信息）和 tmpfs（/tmp、/dev/shm）"],
        read=["Linux 的 VFS 文档（Documentation/filesystems/vfs.rst）", "UNIX Internals（Vahalia）中 vnode 一章"],
        spec=["mount 支持 `tmpfs`、`proc`、`devfs`", "`/proc/<pid>/stat`、`/proc/meminfo`、`/proc/net/*` 的格式由你自定，系统监视器是它们的使用者"],
        steps=["抽出 vnode 接口，把原有文件系统改成它的一个实现", "实现挂载点穿越", "实现三个伪文件系统", "跑 tests/os/vfs"],
        tests=[T("os/vfs")],
        think=["路径解析遇到挂载点时如何切换文件系统？", "procfs 的内容是什么时候生成的？"]),
    dict(
        id="os-11", title="mmap 与共享内存", phase=3, pre=["os-10"],
        goal=["用 VMA 描述进程地址空间，实现匿名与文件映射、MAP_SHARED/MAP_PRIVATE", "实现缺页处理、memfd_create 与 ftruncate"],
        read=["OSTEP 第 23 章", "Linux 的 mm/mmap.c 概览"],
        spec=["共享映射的页在进程间共享同一物理页并有引用计数", "窗口服务器（gui-02）依靠 memfd + MAP_SHARED 与客户端共享窗口缓冲区"],
        steps=["引入 VMA 列表，按 VMA 处理缺页", "实现文件映射的按需读入与 MAP_SHARED 回写", "实现 memfd", "跑 tests/os/mmap"],
        tests=[T("os/mmap")],
        think=["写时复制的 fork 与 MAP_PRIVATE 的关系？", "munmap 一个区间的中间部分时 VMA 怎么处理？"]),
    dict(
        id="os-12", title="信号、TTY 行规程与伪终端", phase=3, pre=["os-11"],
        goal=["实现信号的发送、屏蔽、投递和 rt_sigreturn，信号帧保存 FP/SVE 状态", "实现 TTY 行规程（规范模式、回显、^C）与进程组",
              "实现伪终端（/dev/ptmx 与 /dev/pts/N），供终端模拟器使用"],
        read=["APUE 第 10 章（信号）与第 18、19 章（终端与伪终端）", "The TTY demystified（Linus Åkesson）"],
        spec=["信号帧布局自定，但必须满足 abi.md §6", "ioctl 支持 syscalls.md §2 列出的终端命令"],
        steps=["在返回用户态前检查挂起信号并构造信号帧", "实现 sigaction/sigprocmask/kill", "实现行规程与前台进程组",
               "实现 PTY 主从设备对", "跑 tests/os/signal 与 tests/os/tty"],
        tests=[T("os/signal"), T("os/tty")],
        think=["为什么信号处理函数返回需要一个“跳板”？", "^C 是如何变成 SIGINT 送到前台进程组的？"]),
    dict(
        id="os-13", title="I/O 多路复用与本地 IPC", phase=3, pre=["os-12"],
        goal=["实现等待队列与 ppoll/epoll", "实现 AF_UNIX 流式与数据报套接字、socketpair，以及用 SCM_RIGHTS 传递文件描述符"],
        read=["The Linux Programming Interface 第 57、61、63 章", "docs/spec/net.md §3"],
        spec=["管道、TTY、套接字都要支持 poll", "SCM_RIGHTS 在接收方安装新的文件描述符"],
        steps=["给每类文件实现 poll 操作与唤醒", "实现 ppoll 与 epoll", "实现 AF_UNIX 套接字", "实现 sendmsg/recvmsg 的辅助数据", "跑 tests/os/ipc"],
        tests=[T("os/ipc")],
        think=["epoll 相比 poll 解决了什么问题？", "传递文件描述符时，引用计数怎么变化？"]),
    dict(
        id="os-14", title="图形与输入驱动：virtio-gpu、virtio-input", phase=4, pre=["os-11"],
        goal=["写 virtio-gpu 2D 驱动，提供可 mmap 的帧缓冲设备 /dev/fb0", "写 virtio-input 驱动，提供 /dev/input/event0（键盘）和 event1（指针）"],
        read=["VIRTIO 1.2 §5.7、§5.8", "Linux 的 evdev 接口（struct input_event）"],
        spec=["就绪后打印 `[gui] framebuffer 1024x768` 与 `[gui] input keyboard tablet`",
              "/dev/fb0 的 ioctl：`0x4F00` 取 `{宽, 高, 行跨度, 格式}`，`0x4F01` 刷新矩形 `{x, y, w, h}`（OneOS 自定）",
              "事件记录与 Linux 相同：`struct input_event { long sec, usec; unsigned short type, code; int value; }`"],
        steps=["复用 virtio 驱动框架，初始化 controlq", "创建 2D 资源、挂接 backing、设置 scanout", "实现 /dev/fb0 的 mmap 与刷新",
               "实现 input 事件队列与 /dev/input/event*", "用 QEMU 的 `make run GUI=on` 看到画面"],
        tests=[T("os/boot", r"gpu")], accept=BOOT_LOG,
        think=["为什么帧缓冲刷新要按矩形而不是整屏？", "绝对坐标指针的 32767 量程如何换算成像素？"]),
]
