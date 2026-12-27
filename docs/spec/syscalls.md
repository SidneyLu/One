# 系统调用：Linux AArch64 ABI 子集

OneOS 实现 Linux AArch64（asm-generic）系统调用的一个子集，编号、参数、结构体布局和错误码都与 Linux 相同。这样用户程序可以先在 `qemu-aarch64`（直接使用宿主 Linux 内核）上验证，再拿到 OneOS 上运行；one-emu 的用户态模式也实现同一套接口。

调用约定：`svc #0`，X8 = 调用号，X0–X5 = 参数，返回值在 X0；失败时返回 `-errno`（-4095 到 -1）。系统调用不改变 X1–X30 和 SP（X0 除外）。

## 1. 调用表

“阶段”列给出首次需要的实验：`emu` = one-emu 用户态（emu-06），其余是 OneOS 实验编号。没有列出的调用号返回 `-ENOSYS`。

| 号 | 名称 | 阶段 | 要点 |
|---|---|---|---|
| 17 | getcwd | os-06 | |
| 20 | epoll_create1 | os-13 | 只支持 flags = 0 或 `EPOLL_CLOEXEC` |
| 21 | epoll_ctl | os-13 | ADD/MOD/DEL；`EPOLLIN/OUT/ERR/HUP`，`EPOLLET` 可选 |
| 22 | epoll_pwait | os-13 | sigmask 可以忽略 |
| 23 | dup | os-06 | |
| 24 | dup3 | os-06 | flags 只有 `O_CLOEXEC` |
| 25 | fcntl | os-06 | `F_DUPFD/F_GETFD/F_SETFD/F_GETFL/F_SETFL`（`O_NONBLOCK`） |
| 29 | ioctl | os-06 / os-12 | `TCGETS/TCSETS/TCSETSW/TIOCGWINSZ/TIOCSWINSZ/TIOCSCTTY/TIOCGPGRP/TIOCSPGRP/TIOCGPTN/TIOCSPTLCK`，以及图形/输入设备的私有命令（os-14 自定） |
| 34 | mkdirat | os-06 | |
| 35 | unlinkat | os-06 | `AT_REMOVEDIR` |
| 37 | linkat | os-06 | 可选 |
| 38 | renameat | os-06 | 可选 |
| 39 | umount2 | os-10 | |
| 40 | mount | os-10 | 文件系统类型 `tmpfs`、`proc`、`devfs` |
| 46 | ftruncate | os-11 | |
| 48 | faccessat | os-06 | |
| 49 | chdir | os-06 | |
| 56 | openat | emu / os-06 | 见 §2 的标志 |
| 57 | close | emu / os-06 | |
| 59 | pipe2 | os-06 | flags 只有 `O_CLOEXEC`、`O_NONBLOCK` |
| 61 | getdents64 | os-06 | `struct linux_dirent64` |
| 62 | lseek | emu / os-06 | `SEEK_SET/CUR/END` |
| 63 | read | emu / os-06 | |
| 64 | write | emu / os-06 | |
| 66 | writev | emu / os-06 | |
| 73 | ppoll | os-13 | sigmask 可以忽略 |
| 78 | readlinkat | emu | 可选 |
| 79 | newfstatat | emu / os-06 | `struct stat`（§3） |
| 80 | fstat | emu / os-06 | |
| 93 | exit | emu / os-05 | |
| 94 | exit_group | emu / os-05 | 单线程下与 exit 相同 |
| 96 | set_tid_address | emu | 返回 pid 即可（glibc 启动时调用） |
| 101 | nanosleep | os-05 | |
| 113 | clock_gettime | emu / os-05 | `CLOCK_REALTIME` (0)、`CLOCK_MONOTONIC` (1) |
| 124 | sched_yield | os-05 | |
| 129 | kill | os-05 / os-12 | os-05 只需支持 SIGKILL |
| 134 | rt_sigaction | os-12 | `SA_RESTORER`、`SA_RESTART`、`SA_SIGINFO` |
| 135 | rt_sigprocmask | os-12 | |
| 139 | rt_sigreturn | os-12 | 见 abi.md §6 |
| 142 | reboot | os-08 | `LINUX_REBOOT_CMD_POWER_OFF` 时调用 PSCI SYSTEM_OFF |
| 154 | setpgid | os-12 | |
| 155 | getpgid | os-12 | |
| 157 | setsid | os-12 | |
| 160 | uname | emu / os-06 | `machine = "aarch64"` |
| 167 | prctl | os-09 | `PR_SVE_SET_VL` (50)、`PR_SVE_GET_VL` (51) |
| 172 | getpid | emu / os-05 | |
| 173 | getppid | os-05 | |
| 174–177 | getuid/geteuid/getgid/getegid | emu / os-06 | 返回 0 |
| 179 | sysinfo | os-10 | 系统监视器使用 |
| 198 | socket | os-13 / net-04 | `AF_UNIX`（os-13）、`AF_INET`（net-04） |
| 199 | socketpair | os-13 | `AF_UNIX` |
| 200 | bind | os-13 / net-04 | |
| 201 | listen | os-13 / net-05 | |
| 202 | accept | os-13 / net-05 | |
| 203 | connect | os-13 / net-04 | |
| 204 | getsockname | net-04 | |
| 205 | getpeername | net-05 | |
| 206 | sendto | net-04 | |
| 207 | recvfrom | net-04 | |
| 208 | setsockopt | net-04 | 见 net.md |
| 209 | getsockopt | net-04 | |
| 210 | shutdown | os-13 / net-05 | |
| 211 | sendmsg | os-13 | 支持 `SCM_RIGHTS` |
| 212 | recvmsg | os-13 | 支持 `SCM_RIGHTS` |
| 214 | brk | emu / os-06 | |
| 215 | munmap | emu / os-11 | |
| 220 | clone | os-05 | 只支持 fork 语义：`flags == SIGCHLD`，其余参数为 0 |
| 221 | execve | os-06 | |
| 222 | mmap | emu / os-11 | emu：匿名映射；os-11：加上文件映射、`MAP_SHARED`、`MAP_FIXED` |
| 226 | mprotect | os-11 | |
| 242 | accept4 | os-13 | |
| 260 | wait4 | os-05 | `WNOHANG`；rusage 可以为 NULL |
| 261 | prlimit64 | emu | 返回 `-ENOSYS` 即可 |
| 278 | getrandom | emu / os-06 | |
| 279 | memfd_create | os-11 | |
| 293 | rseq | emu | 返回 `-ENOSYS` 即可 |

## 2. 常量

- `AT_FDCWD = -100`，`AT_REMOVEDIR = 0x200`，`AT_EMPTY_PATH = 0x1000`。
- open 标志（八进制，AArch64 取值）：`O_RDONLY 0`、`O_WRONLY 1`、`O_RDWR 2`、`O_CREAT 0100`、`O_EXCL 0200`、`O_NOCTTY 0400`、`O_TRUNC 01000`、`O_APPEND 02000`、`O_NONBLOCK 04000`、`O_DIRECTORY 040000`、`O_CLOEXEC 02000000`。
- mmap：`PROT_READ 1`、`PROT_WRITE 2`、`PROT_EXEC 4`；`MAP_SHARED 1`、`MAP_PRIVATE 2`、`MAP_FIXED 0x10`、`MAP_ANONYMOUS 0x20`。
- wait：`WNOHANG 1`；退出状态编码 `(code & 0xff) << 8`，被信号杀死为信号号。
- 信号：`SIGHUP 1`、`SIGINT 2`、`SIGQUIT 3`、`SIGILL 4`、`SIGTRAP 5`、`SIGABRT 6`、`SIGBUS 7`、`SIGFPE 8`、`SIGKILL 9`、`SIGUSR1 10`、`SIGSEGV 11`、`SIGUSR2 12`、`SIGPIPE 13`、`SIGALRM 14`、`SIGTERM 15`、`SIGCHLD 17`、`SIGCONT 18`、`SIGSTOP 19`、`SIGTSTP 20`、`SIGTTIN 21`、`SIGTTOU 22`、`SIGWINCH 28`；`SA_SIGINFO 4`、`SA_RESTORER 0x04000000`、`SA_RESTART 0x10000000`；`SIG_BLOCK 0`、`SIG_UNBLOCK 1`、`SIG_SETMASK 2`。
- poll：`POLLIN 1`、`POLLPRI 2`、`POLLOUT 4`、`POLLERR 8`、`POLLHUP 0x10`、`POLLNVAL 0x20`。epoll：`EPOLL_CTL_ADD 1`、`DEL 2`、`MOD 3`，事件位与 poll 相同，`EPOLLET 1<<31`。
- 终端（八进制）：`ISIG 01`、`ICANON 02`、`ECHO 010`、`ICRNL 0400`、`OPOST 01`、`ONLCR 04`；`c_cc` 下标 `VINTR 0`、`VERASE 2`、`VEOF 4`、`VTIME 5`、`VMIN 6`；ioctl 号 `TCGETS 0x5401`、`TCSETS 0x5402`、`TCSETSW 0x5403`、`TIOCSCTTY 0x540E`、`TIOCGPGRP 0x540F`、`TIOCSPGRP 0x5410`、`TIOCGWINSZ 0x5413`、`TIOCSWINSZ 0x5414`、`TIOCGPTN 0x80045430`、`TIOCSPTLCK 0x40045431`。
- socket 相关常量见 [net.md](net.md)。

## 3. 结构体布局

```c
struct stat {                 /* 128 字节 */
    unsigned long st_dev, st_ino;
    unsigned int  st_mode, st_nlink, st_uid, st_gid;
    unsigned long st_rdev, __pad1;
    long          st_size;
    int           st_blksize, __pad2;
    long          st_blocks;
    long          st_atime, st_atime_nsec, st_mtime, st_mtime_nsec, st_ctime, st_ctime_nsec;
    unsigned int  __unused4, __unused5;
};
struct linux_dirent64 { unsigned long d_ino; long d_off; unsigned short d_reclen; unsigned char d_type; char d_name[]; };
struct timespec { long tv_sec; long tv_nsec; };
struct pollfd { int fd; short events; short revents; };
struct epoll_event { unsigned int events; unsigned long data; };   /* AArch64 上不是 packed，共 16 字节 */
struct termios { unsigned int c_iflag, c_oflag, c_cflag, c_lflag; unsigned char c_line, c_cc[19]; };
struct winsize { unsigned short ws_row, ws_col, ws_xpixel, ws_ypixel; };
struct utsname { char sysname[65], nodename[65], release[65], version[65], machine[65], domainname[65]; };
struct sysinfo { long uptime; unsigned long loads[3], totalram, freeram, sharedram, bufferram, totalswap, freeswap;
                 unsigned short procs, pad; unsigned long totalhigh, freehigh; unsigned int mem_unit; char _f[0]; };
```

文件类型（`st_mode & 0170000`）：`S_IFDIR 0040000`、`S_IFCHR 0020000`、`S_IFREG 0100000`、`S_IFIFO 0010000`、`S_IFSOCK 0140000`、`S_IFLNK 0120000`；`d_type`：`DT_DIR 4`、`DT_REG 8`、`DT_CHR 2`、`DT_FIFO 1`、`DT_SOCK 12`。

## 4. 错误码

`EPERM 1`、`ENOENT 2`、`ESRCH 3`、`EINTR 4`、`EIO 5`、`ENXIO 6`、`E2BIG 7`、`ENOEXEC 8`、`EBADF 9`、`ECHILD 10`、`EAGAIN 11`、`ENOMEM 12`、`EACCES 13`、`EFAULT 14`、`EBUSY 16`、`EEXIST 17`、`EXDEV 18`、`ENODEV 19`、`ENOTDIR 20`、`EISDIR 21`、`EINVAL 22`、`ENFILE 23`、`EMFILE 24`、`ENOTTY 25`、`EFBIG 27`、`ENOSPC 28`、`ESPIPE 29`、`EROFS 30`、`EMLINK 31`、`EPIPE 32`、`ERANGE 34`、`ENAMETOOLONG 36`、`ENOSYS 38`、`ENOTEMPTY 39`、`ENOTSOCK 88`、`EDESTADDRREQ 89`、`EMSGSIZE 90`、`EPROTOTYPE 91`、`ENOPROTOOPT 92`、`EPROTONOSUPPORT 93`、`EOPNOTSUPP 95`、`EAFNOSUPPORT 97`、`EADDRINUSE 98`、`EADDRNOTAVAIL 99`、`ENETUNREACH 101`、`ECONNABORTED 103`、`ECONNRESET 104`、`ENOBUFS 105`、`EISCONN 106`、`ENOTCONN 107`、`ETIMEDOUT 110`、`ECONNREFUSED 111`、`EHOSTUNREACH 113`、`EALREADY 114`、`EINPROGRESS 115`。

## 5. 与 Linux 的差别

- 没有线程：`clone` 只有 fork 语义，没有 futex。
- 没有用户和权限：uid/gid 永远是 0，权限位只保存、不检查。
- OneOS 的 `/proc` 只提供 [net.md](net.md) 与讲义中列出的文件，格式由 OneOS 自定（系统监视器是它唯一的使用者）。
