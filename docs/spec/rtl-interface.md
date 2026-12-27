# RTL 接口：顶层端口与 DPI-C

one-cpu 由你用 SystemVerilog（Verilator 支持的可综合子集）编写，放在 `arch/rtl/src/`。测试平台（`arch/rtl/sim/`，已提供）负责时钟、复位、内存、外设、半主机和对拍。两者之间只有下面这些接口；DPI 声明在 `arch/rtl/sim/include/one_dpi.svh` 中，在你的 RTL 里 `` `include "one_dpi.svh" `` 即可使用。

## 1. 顶层模块

```systemverilog
module one_cpu_top #(parameter int VLEN = 128) (
    input logic clk,
    input logic rst_n   // 低有效同步复位：仿真开始时保持 10 个周期
);
```

- `VLEN` 是 SVE 向量长度（128 或 256），由 `make -C arch/rtl VLEN=256` 传入；Vn 是 Zn 的低 128 位。
- 复位后的体系结构状态与 platform.md §3 相同；复位 PC 通过 `one_reset_pc()` 取得。
- 通用定时器的计数器每个时钟周期加 1，`CNTFRQ_EL0` 读出 62 500 000。

## 2. DPI-C 函数

```systemverilog
// 复位入口
import "DPI-C" function longint unsigned one_reset_pc();
// RAM（0x4000_0000 起）：按 8 字节对齐访问；mask 的第 i 位对应第 i 个字节
import "DPI-C" function longint unsigned one_pmem_read(input longint unsigned addr);
import "DPI-C" function void one_pmem_write(input longint unsigned addr, input longint unsigned data,
                                            input byte unsigned mask);
// 外设空间（0x4000_0000 以下）：size 为 1/2/4/8；每次调用都有副作用，不能投机地读
import "DPI-C" function longint unsigned one_mmio_read(input longint unsigned addr, input int size);
import "DPI-C" function void one_mmio_write(input longint unsigned addr, input int size,
                                            input longint unsigned data);
// 半主机：执行 HLT #0xF000 时调用，返回值写回 X0
import "DPI-C" function longint unsigned one_semihost(input longint unsigned op, input longint unsigned arg);
// 每提交一条指令调用一次（按程序顺序）。flags: bit0 = MMIO 读，bit1 = 这条指令之前进入了 IRQ 异常
import "DPI-C" function void one_commit(input longint unsigned pc, input int unsigned insn,
                                        input byte unsigned nzcv, input byte unsigned flags);
// 登记寄存器堆，供对拍读取：gpr 共 32 项，[31] 为当前 SP；向量与谓词寄存器堆可选
import "DPI-C" function void one_set_gpr_ptr(input logic [63:0] gpr []);
import "DPI-C" function void one_set_vreg_ptr(input logic [VLEN-1:0] vreg []);
import "DPI-C" function void one_set_preg_ptr(input logic [VLEN/8-1:0] preg []);
// 中断：GIC 在测试平台一侧（复用 one-emu 的外设模型），CPU 只看到一根 IRQ 线
import "DPI-C" function bit one_irq_pending();
import "DPI-C" function void one_ppi_level(input int intid, input bit level);  // 把核内定时器的 PPI 30 送给 GIC
// 只有占位模块调用：告诉测试平台 RTL 尚未实现
import "DPI-C" function void one_unimplemented();
```

## 3. 时序约定

- 内存和外设函数可以在 `always_comb` 中调用（单周期 CPU 的组合读），也可以在 `always_ff` 中调用（带延迟的存储器）；写操作立即生效。实现 cache 之后，所有对 RAM 的访问都应经过你的 cache 和总线，测试平台只充当主存。
- 测试平台在每个时钟上升沿的求值结束后才处理本周期内的 `one_commit`，所以在写回寄存器堆的同一个周期调用它即可，读到的寄存器堆已经是更新后的值。
- `one_set_gpr_ptr` 等登记函数在 `initial` 块里调用一次。
- 仿真在半主机 `SYS_EXIT` 时结束；超过 `--max-cycles`（默认 5000 万）以退出码 124 结束。

## 4. 构建与调试

- `make -C arch/rtl`：构建 `build/rtl/one-cpu-sim`（这条命令转给 CMake）。`VLEN=256`、`DIFFTEST=1`（链接 `build/emu/libemu.a`）、`TRACE=1`（生成 FST 波形，运行时加 `--wave 文件.fst`，用 GTKWave 或 Surfer 查看）。直接配置时写成 `-DVLEN=256 -DDIFFTEST=1 -DTRACE=1`。
- `make -C arch/rtl lint`：`verilator --lint-only -Wall`。
- `--perf`：结束时打印周期数、提交指令数和 IPC。
