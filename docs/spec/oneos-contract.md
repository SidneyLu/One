# OneOS 与测试运行器之间的约定

测试运行器只通过串口观察 OneOS。下面三条约定让测试可以在不知道 OneOS 内部结构的情况下检查它。

## 1. 启动日志

内核在下列时刻向 UART 打印**一整行**（行首不能有别的内容，前后可以有其他行）。`tests/os/boot/` 中的 `osboot` 场景按这些正则等待，所以在没有文件系统和 shell 的早期实验里也能自动验收。

| 实验 | 时刻 | 行（正则） |
|---|---|---|
| os-01 | C 代码开始运行 | `^OneOS booting` |
| os-02 | 处理完前 3 次定时器中断 | `^\[irq\] timer ok` |
| os-03 | 物理页分配器初始化完成 | `^\[mm\] \d+ MiB free` |
| os-04 | 打开 MMU，内核运行在高半区 | `^\[vm\] paging on` |
| os-05 | 第一个用户进程开始运行 | `^\[proc\] init started` |
| os-06 | `/init`（ELF，文件系统就绪前可以嵌在内核镜像里）用 `write(1, …)` 打印 | `^init: hello from user space` |
| os-07 | 根文件系统挂载完成 | `^\[fs\] root mounted` |
| os-09 | FP/SIMD/SVE 惰性切换就绪 | `^\[fpu\] lazy switching on, max vl \d+` |
| net-01 | 第一块网卡就绪 | `^\[net\] if0 up mac 52:54:00:12:34:56` |
| net-02 | 通过 ARP 解析出网关 | `^\[net\] gateway 10\.0\.2\.2 is 52:55:0a:00:02:02` |
| net-04 | DHCP 拿到地址 | `^\[net\] dhcp if0 10\.0\.2\.15/24` |
| os-14 | 显卡与输入设备就绪 | `^\[gui\] framebuffer 1024x768` 和 `^\[gui\] input keyboard tablet` |

## 2. shell

`/bin/sh`（os-08）必须：

- 在等待命令时打印提示符 `$ `（美元符号加一个空格，后面不换行）；
- 支持用 `;` 分隔的多条命令、内建命令 `cd`、`echo`、`poweroff`（调用 `reboot(LINUX_REBOOT_CMD_POWER_OFF)`），以及在参数中（包括双引号内）展开 `$?`；
- 行末的 `&` 把该条命令放到后台（shell 不等待它）。测试用它启动 `echod`、`httpd`、`tcprecv`、`ripd`，然后继续发下一条命令；
- 运行程序时把它的 stdout 和 stderr 接到控制台。

测试运行器执行一条命令的方式是发送 `命令; echo "@@rc=$?"` 和回车，然后读到 `@@rc=数字` 为止。终端回显、`\r\n` 换行都没有关系，运行器会处理。

## 3. 测试镜像

- 运行器复制 `build/os/rootfs/`，加入测试程序（`/test/名字`）和标记文件 `/etc/onetest`，再用 mkfs 生成临时镜像。
- 存在 `/etc/onetest` 时，init 为整个会话设置 `ONE_TEST=1`（GUI 钩子见 gui-test-hooks.md）。
- 网络配置写在 `/etc/net.conf`（见 net.md §1、§2）。
