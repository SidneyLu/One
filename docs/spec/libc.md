# one-libc 接口规格

one-libc（`toolchain/libc/`，tc-05）是 OneOS 上所有用户程序的 C 库。OS、网络和 GUI 的测试程序**只使用本文件列出的接口**，所以它们也能链接 glibc 在 Linux（`qemu-aarch64`）上运行，用来生成黄金输出。系统调用的编号与结构体见 [syscalls.md](syscalls.md)。

## 1. 构建与启动

- 头文件放在 `toolchain/libc/include/`，包括独立环境的那几个（`stddef.h`、`stdarg.h`、`stdbool.h`、`stdint.h`、`limits.h`），用编译器内建实现（例如 `typedef __builtin_va_list va_list;`），这样 clang 和 one-cc 都能使用。`arm_neon.h`、`arm_sve.h` 由编译器提供，不属于 libc。
- 用户程序用 `-nostdinc -isystem toolchain/libc/include` 编译（`xcc --target oneos` 会自动加上）。
- `crt1.o` 中的 `_start`：从栈上取 argc/argv/envp（[abi.md](abi.md) §5），设置 `environ`，调用 `main(argc, argv, envp)`，再以返回值调用 `exit`。`exit` 依次执行 `atexit` 注册的函数、刷新所有 stdio 流，最后调用 `exit_group`。
- 代码必须能被 one-cc 编译（只用 OneC 子集，见 [onec.md](onec.md)）；`setjmp/longjmp` 和系统调用封装可以用汇编实现。

## 2. 头文件与函数

| 头文件 | 必须提供 |
|---|---|
| `errno.h` | `errno`（全局 int 即可）和 syscalls.md §4 中的错误码 |
| `stddef.h` `stdint.h` `stdbool.h` `stdarg.h` `limits.h` | 标准类型与宏，`offsetof`、`va_start/va_arg/va_end/va_copy` |
| `string.h` | `memcpy memmove memset memcmp memchr strlen strnlen strcpy strncpy strcat strncat strcmp strncmp strchr strrchr strstr strspn strcspn strpbrk strdup strndup strtok_r strerror` |
| `strings.h` | `strcasecmp strncasecmp` |
| `ctype.h` | `isalpha isdigit isalnum isspace isupper islower isxdigit isprint ispunct iscntrl toupper tolower` |
| `stdlib.h` | `malloc calloc realloc free exit _Exit abort atexit atoi atol strtol strtoul strtoll strtoull abs labs qsort bsearch getenv setenv unsetenv rand srand posix_openpt grantpt unlockpt ptsname`；有浮点后加 `strtod atof` |
| `stdio.h` | `FILE`、`stdin/stdout/stderr`（stdout 连到终端时行缓冲，否则全缓冲；stderr 不缓冲）、`fopen fdopen fclose fread fwrite fgets fputs fputc fgetc getc putc getchar putchar puts fflush feof ferror clearerr fileno fseek ftell rewind remove rename perror`、`printf fprintf dprintf sprintf snprintf vprintf vfprintf vdprintf vsprintf vsnprintf`、`sscanf`（`%d %u %x %s %c`） |
| `unistd.h` | `read write close lseek pipe pipe2 dup dup2 fork execve execv execvp _exit getpid getppid getuid chdir getcwd unlink rmdir link access isatty sleep usleep setsid setpgid getpgid tcgetpgrp tcsetpgrp` |
| `fcntl.h` | `open openat fcntl` 与 `O_*`、`AT_*`、`F_*` 常量 |
| `sys/types.h` | `pid_t uid_t gid_t mode_t off_t ssize_t size_t time_t` |
| `sys/stat.h` | `stat fstat lstat mkdir` 与 `S_IS*` 宏 |
| `sys/wait.h` | `wait waitpid` 与 `WIFEXITED WEXITSTATUS WIFSIGNALED WTERMSIG` |
| `sys/mman.h` | `mmap munmap mprotect memfd_create` |
| `dirent.h` | `opendir fdopendir readdir closedir`（`struct dirent` 至少有 `d_ino d_type d_name`） |
| `signal.h` | `signal sigaction sigemptyset sigfillset sigaddset sigdelset sigismember sigprocmask kill raise` |
| `poll.h` / `sys/epoll.h` | `poll`（用 ppoll 实现）/ `epoll_create1 epoll_ctl epoll_wait` |
| `sys/socket.h` | `socket socketpair bind listen accept accept4 connect send recv sendto recvfrom sendmsg recvmsg setsockopt getsockopt getsockname getpeername shutdown`，`struct msghdr`、`struct cmsghdr` 与 `CMSG_*` 宏 |
| `sys/un.h` | `struct sockaddr_un` |
| `netinet/in.h` `arpa/inet.h` | `struct sockaddr_in`、`INADDR_ANY`、`htons htonl ntohs ntohl inet_addr inet_aton inet_ntoa inet_pton inet_ntop`（只要求 AF_INET） |
| `netdb.h` | `gethostbyname`（DNS 查询走 UDP，服务器取自 `/etc/resolv.conf`，默认 `10.0.2.3`，见 net.md）、`h_errno` |
| `termios.h` / `sys/ioctl.h` | `tcgetattr tcsetattr cfmakeraw` / `ioctl` |
| `time.h` / `sys/time.h` | `time clock_gettime nanosleep gmtime_r strftime`（`%Y %m %d %H %M %S`）/ `gettimeofday` |
| `sys/utsname.h` `sys/sysinfo.h` `sys/prctl.h` `sys/random.h` | `uname` / `sysinfo` / `prctl` / `getrandom` |
| `setjmp.h` | `setjmp longjmp`（保存 X19–X30、SP，启用浮点后加 D8–D15） |
| `assert.h` | `assert`（失败时打印 `file:line: Assertion 'expr' failed.` 并 `abort`） |
| `math.h` | 有浮点后提供：`sqrt fabs floor ceil fmin fmax` |

## 3. printf 的格式

- 标志 `- + 空格 0 #`，宽度和精度（含 `*`），长度修饰 `hh h l ll z t`，转换 `d i u o x X c s p %`；`%p` 输出 `0x` 加小写十六进制。
- 有浮点后增加 `f e g`（以及 `F E G`）。输出必须与 glibc 相同，即正确舍入的十进制；测试只用 |x| < 10^15 且精度不超过 9 的值。
- `snprintf` 返回“本应写出”的长度。

## 4. 与测试的关系

- tc-05 的验收测试（`tests/libc/`）把同一个测试程序分别链接 glibc 和 one-libc，在 `qemu-aarch64` 上比较输出。
- C 编译器测试（`tests/cc/`）**不依赖** libc：它们用自带的小运行时 `tests/cc/rt/`，这样前端和后端的进度不受 libc 影响。
