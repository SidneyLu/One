# Lab data: arch/rtl (SystemVerilog CPU). Rendered by tools/gen/gen_labs.py.
RTL = {"PLATFORM": "rtl"}


def T(suite, filter=None, **knobs):
    t = {"suite": suite}
    if filter:
        t["filter"] = filter
    if knobs:
        t["knobs"] = knobs
    return t


LABS = [
    dict(
        id="rtl-01", title="Verilator 流程、波形与 ALU 随机测试", phase=1, pre=[],
        goal=["熟悉 Verilator 的工作方式：SystemVerilog 编译成 C++ 模型，由 C++ 测试平台驱动",
              "写出 one-cpu 的第一个模块（64 位 ALU），用随机测试对照 C 参考模型验证",
              "学会生成和查看 FST 波形"],
        read=["Verilator 手册：Overview、Connecting to C++、DPI", "docs/spec/rtl-interface.md 与 arch/rtl/README.md",
              "Digital Design and Computer Architecture: ARM Edition 第 4、5 章（SystemVerilog 与运算部件）"],
        spec=["顶层模块 `one_cpu_top #(VLEN)(clk, rst_n)` 的端口不能改", "删除占位模块中的 `one_unimplemented()` 调用后，`one-cpu-sim --probe` 必须返回 0",
              "`make -C arch/rtl lint` 不能有错误"],
        steps=["读 arch/rtl/sim/main.cpp，弄清时钟、复位和 DPI 调用的时序",
               "写 ALU 模块（加、减、与、或、异或、移位，输出 NZCV）",
               "在 `arch/rtl/` 下另建一个小测试平台（或用 Verilator 的 `--binary`）对 ALU 做随机测试，参考值用 C 计算",
               "把顶层改成一个只实例化 ALU、在复位后什么也不做的空壳，跑通 probe", "用 `TRACE=1` 生成波形并用 GTKWave 查看"],
        tests=[T("rtl", r"probe")],
        think=["Verilator 是周期仿真器，它不支持 `#10` 这样的延迟。这对写测试平台有什么影响？",
               "为什么 ALU 的 V 标志不能简单用“结果符号位变化”判断？"]),
    dict(
        id="rtl-02", title="单周期 mini-A64 CPU", phase=1, pre=["rtl-01", "emu-02"],
        goal=["实现能执行 isa-subset.md `mini` 全部指令的单周期 CPU", "通过 DPI 访问内存、调用半主机，并在每条指令提交时调用 `one_commit`"],
        read=["Computer Organization and Design ARM Edition 第 4.1–4.4 节（LEGv8 单周期数据通路）", "Arm ARM C4.1（顶层编码）",
              "docs/spec/rtl-interface.md §2、§3"],
        spec=["指令和数据都通过 `one_pmem_read/one_pmem_write` 访问（组合读即可）", "`HLT #0xF000` 时调用 `one_semihost(X0, X1)` 并把返回值写回 X0",
              "登记通用寄存器堆（`one_set_gpr_ptr`），提交日志和对拍都要用它"],
        steps=["画出数据通路：PC → 取指 → 译码 → 寄存器堆 → ALU → 访存 → 写回", "按 mini 指令列出控制信号表，写译码器",
               "实现寄存器堆（注意寄存器 31 在 ADD 立即数里是 SP、在其他地方是 XZR）", "接上 DPI 内存与半主机", "跑 `make test LAB=rtl-02`"],
        tests=[T("isa/mini", **RTL)],
        think=["单周期 CPU 的时钟周期由哪条指令决定？", "为什么把 SP 和 XZR 都编码为 31 在硬件上是可行的？"]),
    dict(
        id="rtl-03", title="整数 ISA 补全：位掩码译码、移位扩展、位域、条件选择、多周期除法", phase=1, pre=["rtl-02", "emu-03"],
        goal=["把单周期 CPU 扩展到 `int` 标签的大部分指令", "用组合逻辑实现 DecodeBitMasks 与通用的位域单元",
              "实现多周期除法器和全部寻址方式"],
        read=["Arm ARM 伪代码 `DecodeBitMasks`、`UBFM`、`ExtendReg`、`ShiftReg`", "Computer Organization and Design ARM Edition 第 3 章（乘除法硬件）"],
        spec=["除法器可以多周期，期间不提交指令", "LSE 原子与独占访问不在本实验要求内（rtl-07 之后可选）"],
        steps=["实现“移位/扩展操作数”单元，供算术与逻辑指令共用", "实现位掩码立即数译码与 UBFM/SBFM/BFM（旋转 + 掩码 + 合并）",
               "实现乘法（可以用 `*`，由综合工具推断）与多周期除法", "补齐访存寻址方式、LDP/STP、条件分支类指令"],
        tests=[T("isa/int", r"/(dp_|br_|ls_(basic|index|regoff|pair|literal))", **RTL)],
        think=["DecodeBitMasks 在硬件里需要多少级逻辑？能否用查表替代？", "多周期除法和流水线化除法各有什么取舍？"]),
    dict(
        id="rtl-04", title="与 one-emu 锁步对拍", phase=1, pre=["rtl-03", "emu-05"],
        goal=["用 `DIFFTEST=1` 构建测试平台，让 RTL 与 one-emu 的参考实例逐指令比对", "学会用对拍结果和波形快速定位 RTL 错误"],
        read=["docs/spec/difftest.md §5", "arch/rtl/sim/difftest.cpp"],
        spec=["`one-cpu-sim --difftest` 不一致时退出码为 3，并打印最近 16 条提交"],
        steps=["确认 libemu 已实现（emu-05）", "`make -C arch/rtl DIFFTEST=1`，用 `--difftest` 运行 ISA 测试",
               "故意在 ALU 里注入一个错误，观察对拍如何报告", "跑 `make test LAB=rtl-04`"],
        tests=[T("rtl", r"difftest")],
        think=["只比较“写回的寄存器”和比较“全部寄存器”各有什么优缺点？", "如果 RTL 一个周期提交两条指令，对拍要怎么处理？"]),
    dict(
        id="rtl-05", title="五级流水线：前递、冒险与冲刷", phase=2, pre=["rtl-04"],
        goal=["把单周期 CPU 改造成 IF/ID/EX/MEM/WB 五级流水线", "实现数据前递、load-use 停顿、分支冲刷，正确处理 NZCV 相关",
              "用周期计数和提交计数计算 CPI"],
        read=["Computer Organization and Design ARM Edition 第 4.5–4.9 节", "Computer Architecture: A Quantitative Approach 附录 C"],
        spec=["一个周期最多提交一条指令", "对拍必须全程通过；`--perf` 打印 IPC"],
        steps=["加入流水线寄存器，先不处理冒险，只跑无相关的程序", "加入前递网络与冒险检测单元",
               "实现分支在 EX 阶段决断与错误路径冲刷", "处理 NZCV 前递与多周期除法的停顿", "用对拍跑完 `tests/isa/int`"],
        tests=[T("isa/int", **RTL), T("rtl", r"difftest")],
        think=["哪些 A64 指令会同时读三个寄存器？这对前递网络有什么影响？", "把分支决断提前到 ID 阶段有什么代价？"]),
    dict(
        id="rtl-06", title="分支预测：BTB、gshare、返回地址栈", phase=2, pre=["rtl-05"],
        goal=["在取指阶段加入 BTB、gshare 方向预测器和返回地址栈", "与 emu-11 的预测器模型比较命中率，理解时序更新带来的差异"],
        read=["Computer Architecture: A Quantitative Approach 第 3.3 节", "McFarling, Combining Branch Predictors（gshare）"],
        spec=["预测错误必须在决断阶段恢复，对拍保持通过", "建议用 `$display` 或额外的 DPI 调用输出预测统计，与 one-emu 的 `--perf` 对比"],
        steps=["实现 BTB（直接映射即可）与预测下一 PC", "实现 gshare 与全局历史寄存器的推测更新与恢复",
               "实现返回地址栈（BL 压栈、RET 弹栈）", "用 tests/bench 中的程序比较预测前后的 IPC"],
        tests=[T("isa/int", r"/br_", **RTL)],
        accept="预测器的质量没有自动验收；请记录 IPC 和命中率，与 emu-11 的模型对比，写进笔记。",
        think=["为什么 RTL 的命中率通常低于“理想更新”的模型？", "返回地址栈在递归很深时会怎样？"]),
    dict(
        id="rtl-07", title="存储层次：总线、指令/数据 cache、MMIO", phase=2, pre=["rtl-05"],
        goal=["设计一个简单的握手总线（valid/ready），把取指和访存接到 I-cache、D-cache", "主存由测试平台的 DPI 内存充当并加上延迟",
              "外设访问不经过 cache"],
        read=["Computer Organization and Design ARM Edition 第 5 章", "AMBA AXI 规范中握手的概念（不必实现完整 AXI）"],
        spec=["0x4000_0000 以下为外设空间，直接调用 `one_mmio_read/write`，并在提交时置 MMIO 标志", "cache 可以是直接映射、写回写分配"],
        steps=["把访存改成“请求-响应”接口，允许多周期", "实现直接映射 I-cache，再实现写回 D-cache",
               "给主存模型加可配置延迟，观察 IPC 变化", "确认 UART 输出仍然正确"],
        tests=[T("isa/int", **RTL), T("isa/sys", r"/uart", **RTL)],
        think=["写回 cache 在什么时候必须把脏行写回？", "为什么 MMIO 读绝不能被投机执行？"]),
    dict(
        id="rtl-08", title="异常、系统寄存器、定时器中断、精确异常", phase=2, pre=["rtl-07", "emu-07"],
        goal=["实现 EL0/EL1、异常进入与 ERET、主要系统寄存器", "在流水线中实现精确异常", "实现通用定时器和 IRQ（中断控制器由测试平台用 one-emu 的设备模型提供）"],
        read=["Arm ARM D1", "Computer Architecture: A Quantitative Approach 附录 C.4（精确异常）"],
        spec=["定时器 PPI 通过 `one_ppi_level` 送给测试平台；IRQ 线通过 `one_irq_pending` 读回", "进入 IRQ 异常的那条提交带 IRQ 标志（difftest.md §5）"],
        steps=["加入系统寄存器堆与 MRS/MSR", "实现同步异常：在 WB 阶段统一处理，冲刷后续指令",
               "实现 IRQ：在指令边界采样 `one_irq_pending`", "实现定时器比较逻辑"],
        tests=[T("isa/sys", r"/(exc_|el0_|sysreg|daif)", **RTL)],
        think=["为什么异常最好在流水线的最后一级统一处理？", "ERET 之后流水线里已经取进来的指令怎么办？"]),
    dict(
        id="rtl-09", title="NEON 整数子集", phase=3, pre=["rtl-08", "emu-13"],
        goal=["加入 128 位 V 寄存器堆和按车道并行的整数 SIMD 单元", "实现 neon-int 中的算术、比较、移位、宽窄、置换、归约与 LD1/ST1"],
        read=["Arm ARM C7 中 Advanced SIMD 整数指令", "Arm Learn the architecture：Neon programmer's guide"],
        spec=["登记向量寄存器堆（`one_set_vreg_ptr`）以便对拍", "浮点 SIMD 不在要求内"],
        steps=["实现 V 寄存器堆（两个读口、一个写口起步）", "实现按元素大小切分的车道 ALU", "实现归约树与置换网络", "实现 128 位访存"],
        tests=[T("isa/neon", r"/neon_(int|widen|sat|perm|reduce|ldst|dup)", **RTL)],
        think=["车道 ALU 如何复用同一套加法器支持 8/16/32/64 位元素？", "ADDV 的归约树需要几级？"]),
    dict(
        id="rtl-10", title="SVE2 整数子集：谓词寄存器与谓词化访存", phase=3, pre=["rtl-09", "emu-14"],
        goal=["加入 Z 寄存器（VLEN 位）和 P 寄存器，实现谓词化的整数运算", "实现 WHILE、PTEST 与标志、INC/CNT、谓词化连续加载存储和部分 SVE2 指令"],
        read=["Arm ARM 中 SVE 整数指令与谓词指令", "Introduction to SVE2（Arm）"],
        spec=["用 `make -C arch/rtl VLEN=256` 构建；`tests/isa/sve2` 在 VL = 256 下运行", "登记谓词寄存器堆（`one_set_preg_ptr`）"],
        steps=["把 V 寄存器堆扩成 Z 寄存器堆（低 128 位共享）", "实现 P 寄存器堆与谓词运算", "让车道 ALU 带上谓词（合并/清零）",
               "实现带字节使能的谓词化访存", "实现 WHILELO 与 PTEST 标志"],
        tests=[T("isa/sve2", r"/(sve_(pred|while|count|int|reduce|perm|ldst|ffr)|sve2_int)", **RTL)],
        think=["谓词化访存在 cache 行边界上要注意什么？", "VLEN 参数化让哪些部分的面积随之线性增长？"]),
    dict(
        id="rtl-11", title="MMU：TLB 与硬件页表遍历，在 RTL 上启动 OneOS", phase=4, pre=["rtl-10", "emu-09", "os-08"],
        goal=["实现 TLB 与硬件页表遍历器（4KB、4 级），支持 TTBR0/TTBR1 与 ASID", "用 one-emu 的设备模型作外设，在 RTL 上启动 OneOS 到 shell"],
        read=["Arm ARM 中 VMSAv8-64 一章", "Computer Architecture: A Quantitative Approach 第 2.4 节（虚拟内存与 TLB）"],
        spec=["页表遍历通过数据 cache 或直接访问主存均可", "启动 OneOS 用 `--emu-devices` 或 `--disk`（需要 DIFFTEST=1 构建）"],
        steps=["实现 TLB 查找与缺失时的页表遍历状态机", "实现权限检查与中止异常", "实现 TLBI 与 ASID",
               "先跑 MMU 的 ISA 测试，再启动 OneOS；仿真很慢，耐心等待"],
        tests=[T("isa/sys", r"/(mmu_|at_)", **RTL), T("os/boot", **RTL)],
        think=["页表遍历器访问页表时用物理地址还是虚拟地址？", "TLB 缺失的代价有多大？大页能节省多少？"]),
]
