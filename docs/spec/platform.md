# One-virt 平台规格

One-virt 是 QEMU `virt` 机器（`-M virt,gic-version=2 -cpu max`）的子集。one-emu 和 one-cpu 的测试平台必须实现同样的地址、设备和复位状态，这样同一个 ELF（裸机测试或 OneOS 内核）不改一行就能在三者上运行。启动命令的唯一实现在 `tools/onetest/platform.py`。

## 1. CPU

- 单核（SMP 是进阶选修），指令集见 [isa-subset.md](isa-subset.md)。
- 异常级只有 EL0 和 EL1。EL2/EL3 不实现：访问 EL2/EL3 系统寄存器、执行 SMC 都触发未定义指令异常（EC 0x00）。ERET 的目标是 EL2/EL3 属于非法异常返回，测试不覆盖，OneOS 也不会这样做。`HVC #0` 由平台当作 PSCI 调用处理（见 §7.2）。
- 必须实现的 ID 寄存器字段（OneOS 用它们检测特性）：

| 寄存器 | 字段 | 值 |
|---|---|---|
| ID_AA64PFR0_EL1 | EL0 [3:0]、EL1 [7:4] | 1（只支持 AArch64） |
| ID_AA64PFR0_EL1 | FP [19:16]、AdvSIMD [23:20] | 0（已实现）；不实现 FP 时为 0xF |
| ID_AA64PFR0_EL1 | SVE [35:32] | 1 |
| ID_AA64ZFR0_EL1 | SVEver [3:0] | 1（SVE2） |
| ID_AA64ISAR0_EL1 | Atomic [23:20] | 2（LSE） |
| ID_AA64MMFR0_EL1 | PARange [3:0]、TGran4 [31:28] | 1（36 位 PA）、0（支持 4KB 粒度） |

  其余 ID 寄存器读出 0 即可。MIDR_EL1 建议与 QEMU `-cpu max` 相同（0x000f0510），测试不检查。

## 2. 内存映射

| 物理地址 | 大小 | 设备 | 中断 |
|---|---|---|---|
| `0x0800_0000` | 64 KiB | GICv2 分发器（GICD） | |
| `0x0801_0000` | 64 KiB | GICv2 CPU 接口（GICC） | |
| `0x0900_0000` | 4 KiB | PL011 UART0 | SPI 1 = INTID 33 |
| `0x0a00_0000 + 0x200 × n` | 0x200 × 7 | virtio-mmio 槽位 n = 0..6（见 §8.2） | SPI 16+n = INTID 48+n |
| `0x4000_0000` | 默认 128 MiB（最大 1 GiB） | RAM | |

QEMU `virt` 上的其他设备（PL031 RTC、fw_cfg、GPIO、PCIe）不属于 One-virt，OneOS 不能依赖它们。建议 one-emu 对未映射的物理地址产生同步外部中止（Data Abort，DFSC = 0b010000）。

## 3. 加载与复位

- 加载：ELF64 的每个 PT_LOAD 段按物理地址 `p_paddr` 装入 RAM，`.bss` 部分清零。内核和裸机测试链接在 **`0x4008_0000`**（RAM 起始处留给 QEMU 放设备树，One-virt 不使用设备树）。
- 复位状态（与 QEMU 一致，one-emu 必须照做，否则轨迹对拍从第一条指令就不一致）：
  - PC = ELF 入口 `e_entry`；EL1h（SPSel = 1）；
  - **PSTATE = `0x400003c5`**：Z = 1，N = C = V = 0，DAIF 全部屏蔽；
  - X0–X30、SP_EL0、SP_EL1 = 0；
  - SCTLR_EL1.M/C/I = 0（MMU 与 cache 关闭）；
  - CPACR_EL1 = 0，FP/SIMD/SVE 指令陷入 EL1，要先打开 CPACR_EL1.FPEN/ZEN；
  - ZCR_EL1.LEN = 0；向量长度由软件写 ZCR_EL1 决定（上限见 §6.2）。

## 4. GICv2（单 CPU）

必须实现的寄存器：

- GICD：`CTLR` (0x000)、`TYPER` (0x004)、`ISENABLERn` (0x100)、`ICENABLERn` (0x180)、`ISPENDRn` (0x200)、`ICPENDRn` (0x280)、`IPRIORITYRn` (0x400)、`ITARGETSRn` (0x800)、`ICFGRn` (0xC00)。
- GICC：`CTLR` (0x000)、`PMR` (0x004)、`BPR` (0x008)、`IAR` (0x00C)、`EOIR` (0x010)。
- 没有挂起中断时 `IAR` 返回 1023。`TYPER.ITLinesNumber` 至少为 2（≥96 个中断号），内核不应依赖它的确切值。
- 单 CPU 的 GICv2 中所有中断都发给这一个 CPU，`ITARGETSRn` 按 GIC 规范可以“读为零、写忽略”（QEMU 就是这样），内核写它无害，但不能依赖读回的值。
- 用到的中断号：PPI 27（虚拟定时器）、PPI 30（EL1 物理定时器）、INTID 33（UART）、INTID 48–52（virtio 槽位 0–4）。不需要 SGI。

## 5. 通用定时器

- `CNTFRQ_EL0` = **62 500 000**（62.5 MHz，与 QEMU 相同）。
- `CNTPCT_EL0`、`CNTVCT_EL0`（CNTVOFF = 0）、`CNTP_CTL/CVAL/TVAL_EL0`、`CNTV_CTL/CVAL/TVAL_EL0`、`CNTKCTL_EL1`。
- 条件 `ENABLE = 1 && CNTPCT >= CVAL` 成立时 `ISTATUS = 1`；若 `IMASK = 0`，对应 PPI 电平有效。
- one-emu 的计数器默认**每执行一条指令加 1**（确定、可重复，便于对拍；这与 QEMU 的 `-icount shift=4` 完全相同），可选 `--realtime` 改为按宿主时间推进。one-cpu 每个时钟周期加 1。

## 6. 向量与浮点

### 6.1 FP/SIMD 访问控制

CPACR_EL1.FPEN（位 21:20）不为 0b11 时，EL0/EL1 的 FP/SIMD 指令陷入 EL1，ESR_EL1.EC = 0x07；ZEN（位 17:16）控制 SVE 指令，EC = 0x19。os-09 用这个机制实现“首次使用时陷入”的惰性上下文切换。

### 6.2 SVE 向量长度

实现支持的最大向量长度（MaxVL）是 2048 位；QEMU `-cpu max` 也是 2048 位。软件通过 `ZCR_EL1.LEN` 选择 VL = (LEN + 1) × 128 位，且只用 2 的幂：128、256、512、1024、2048。one-emu 的 `--sve-vl N` 把 MaxVL 限制为 N。

## 7. 固件服务

### 7.1 半主机（semihosting）

只在 one-emu 的 `--semihosting` 和 QEMU 的 `-semihosting-config enable=on` 下生效。调用方式：在 EL1 执行 `HLT #0xF000`（编码 `0xd45e0000`），W0 是操作号，X1 是参数；未开启半主机或在 EL0 执行时，`HLT` 触发未定义指令异常。

| 操作 | 号 | 参数（X1） | 说明 |
|---|---|---|---|
| SYS_WRITEC | 0x03 | 指向一个字符 | 输出一个字符 |
| SYS_WRITE0 | 0x04 | 指向以 NUL 结尾的字符串 | 输出字符串 |
| SYS_EXIT | 0x18 | 指向两个 64 位字 `{reason, subcode}` | reason = 0x20026（ApplicationExit）时以 `subcode` 作为退出码结束仿真，否则退出码为 1 |
| SYS_EXIT_EXTENDED | 0x20 | 同上 | 同上 |

半主机输出在 one-emu 中写到 stdout；QEMU 由 `platform.py` 把它和 UART 复用到同一个 stdio。

### 7.2 PSCI（HVC #0）

X0 是函数号，结果写回 X0。

| 函数 | 号 | 行为 |
|---|---|---|
| PSCI_VERSION | 0x84000000 | 返回版本号（测试不检查具体值） |
| SYSTEM_OFF | 0x84000008 | 关机，仿真器以退出码 0 结束 |
| SYSTEM_RESET | 0x84000009 | 复位重启 |
| CPU_ON | 0xC4000003 | 启动从核（SMP 选修） |
| MIGRATE 等其余 PSCI 0.2 函数 | 如 0x84000005 | 返回 -1（NOT_SUPPORTED） |

X0 不是 PSCI 函数号时，QEMU 按架构处理这条 HVC（没有 EL2，所以是未定义指令）；one-emu 可以照做，也可以返回 -1，测试不检查这种情况。

## 8. 外设

### 8.1 PL011 UART0

必须实现：`DR` (0x000)、`FR` (0x018，TXFF 位 5、RXFE 位 4、BUSY 位 3)、`IBRD`/`FBRD`/`LCR_H`/`CR`（可写，内容不影响行为）、`IMSC` (0x038)、`RIS` (0x03C)、`MIS` (0x040)、`ICR` (0x044)。发送永远就绪；接收到数据且 `IMSC.RXIM`（位 4）置位时触发 INTID 33。one-emu 的 TX 写 stdout，RX 读 stdin（非阻塞）。

### 8.2 virtio-mmio

只实现 virtio 1.x 的现代接口（MMIO `Version` 寄存器为 2，必须协商 `VIRTIO_F_VERSION_1`），split virtqueue。QEMU 需要 `-global virtio-mmio.force-legacy=false`。槽位固定：

| 槽位 n | 基址 | INTID | 设备（DeviceID） | QEMU 参数 |
|---|---|---|---|---|
| 0 | `0x0a00_0000` | 48 | 块设备 virtio-blk（2） | `virtio-blk-device,bus=virtio-mmio-bus.0` |
| 1 | `0x0a00_0200` | 49 | 网卡 virtio-net（1） | `virtio-net-device,bus=virtio-mmio-bus.1` |
| 2 | `0x0a00_0400` | 50 | 显卡 virtio-gpu（16） | `virtio-gpu-device,xres=1024,yres=768,bus=virtio-mmio-bus.2` |
| 3 | `0x0a00_0600` | 51 | 键盘 virtio-input（18） | `virtio-keyboard-device,bus=virtio-mmio-bus.3` |
| 4 | `0x0a00_0800` | 52 | 绝对坐标指针 virtio-input（18） | `virtio-tablet-device,bus=virtio-mmio-bus.4` |
| 5、6 | `0x0a00_0a00`、`0x0a00_0c00` | 53、54 | 第 2、3 块网卡（只在 netsim 的多网卡节点上出现） | `virtio-net-device,bus=virtio-mmio-bus.5` |

没有挂设备的槽位读出 `MagicValue = 0x74726976`、`Version = 2`、`DeviceID = 0`。各设备的要求：

- **blk**：容量取镜像大小；支持 `VIRTIO_BLK_T_IN`、`VIRTIO_BLK_T_OUT`。
- **net**：MAC 默认 `52:54:00:12:34:56`（`VIRTIO_NET_F_MAC`），一个接收队列和一个发送队列；不提供任何校验和或分段卸载特性，每个帧前有 12 字节的 `virtio_net_hdr`。
- **gpu**：只做 2D：`GET_DISPLAY_INFO`、`RESOURCE_CREATE_2D`、`RESOURCE_ATTACH_BACKING`、`SET_SCANOUT`、`TRANSFER_TO_HOST_2D`、`RESOURCE_FLUSH`，可选 `UPDATE_CURSOR`/`MOVE_CURSOR`；像素格式 `B8G8R8X8_UNORM`；分辨率 1024×768。
- **keyboard**：上报 `EV_KEY`（Linux 键码）和 `EV_SYN`。
- **tablet**：上报 `EV_ABS`（`ABS_X`、`ABS_Y`，范围 0–32767）、`EV_KEY`（`BTN_LEFT` 0x110、`BTN_RIGHT` 0x111、`BTN_MIDDLE` 0x112）和 `EV_SYN`。两种 input 设备通过配置空间的 `ID_NAME` 区分。

## 9. 参照命令行

裸机测试（半主机）：

```sh
qemu-system-aarch64 -M virt,gic-version=2 -cpu max -m 128M -display none -monitor none \
  -chardev stdio,id=con,mux=on -serial chardev:con \
  -semihosting-config enable=on,target=native,chardev=con -kernel test.elf
```

OneOS（全部设备，`GUI=on NET=user`）：

```sh
qemu-system-aarch64 -M virt,gic-version=2 -cpu max -m 512M -kernel build/os/kernel.elf \
  -global virtio-mmio.force-legacy=false -serial mon:stdio -monitor none \
  -drive file=build/os/fs.img,if=none,format=raw,id=hd0 -device virtio-blk-device,drive=hd0,bus=virtio-mmio-bus.0 \
  -netdev user,id=n0,hostfwd=tcp::8080-:80,hostfwd=tcp::2323-:23,hostfwd=tcp::5555-:5555 \
  -device virtio-net-device,netdev=n0,bus=virtio-mmio-bus.1 \
  -device virtio-gpu-device,xres=1024,yres=768,bus=virtio-mmio-bus.2 \
  -device virtio-keyboard-device,bus=virtio-mmio-bus.3 -device virtio-tablet-device,bus=virtio-mmio-bus.4 \
  -display gtk
```

one-emu 和 one-cpu-sim 的对应选项见 [tool-cli.md](tool-cli.md)。
