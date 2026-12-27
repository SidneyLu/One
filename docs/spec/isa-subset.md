# Armv9-A 指令子集与特性标签

权威定义是 *Arm Architecture Reference Manual for A-profile architecture*（DDI 0487，下称 Arm ARM）。本文件规定 One 需要实现**哪一部分**，并把它切成几个特性标签。每个测试目录在 `onetest.json` 中声明需要的标签，每个组件只需要通过它已声明支持的标签对应的测试。

| 标签 | 内容 | 首次需要的实验 |
|---|---|---|
| `mini` | 约 20 条最基本的 64 位指令 | rtl-02、emu-02 |
| `int` | 全部用户态整数指令（含 LSE 原子、独占访问） | emu-02、emu-03、rtl-03 |
| `sys` | 异常、系统寄存器、MMU、定时器、屏障 | emu-07、emu-09、rtl-08 |
| `fp` | 标量浮点（单/双精度） | emu-12、tc-12 |
| `neon` | Advanced SIMD（`neon-int`、`neon-fp`） | emu-13、rtl-09 |
| `sve2` | SVE 与 SVE2（`sve-int`、`sve-fp`） | emu-14、rtl-10、tc-13 |

不在子集内：AArch32、加密扩展（AES/SHA/SM3/SM4）、FP16 运算、BF16、I8MM、SME、MOPS、CSSC、TME、RME、EL2/EL3。PAC、BTI、MTE 属于进阶选修。

## 1. mini（rtl-02 单周期 CPU 的目标）

只要求 64 位形式（sf = 1），移位量只要求为 0：

- `ADD`、`ADDS`、`SUB`、`SUBS`（立即数，含 `CMP` 别名；`ADD Xd|SP, Xn|SP, #imm` 中寄存器 31 是 SP，可用来 `mov sp, x0`）
- `ADD`、`ADDS`、`SUB`、`SUBS`、`AND`、`ORR`、`EOR`（移位寄存器形式，移位量 0；`ORR Xd, XZR, Xm` 即 `MOV`）
- `MOVZ`、`MOVK`、`ADR`
- `LDR`、`STR`（64 位，无符号偏移）、`LDRB`、`STRB`（无符号偏移）
- `B`、`BL`、`B.cond`、`CBZ`、`CBNZ`、`RET`
- `NOP`（汇编器对齐填充会产生它）、`HLT #0xF000`（半主机）

## 2. int（全部用户态整数指令）

- **立即数数据处理**：`ADD/ADDS/SUB/SUBS`（含 `LSL #12`）、`MOVZ/MOVN/MOVK`、`ADR/ADRP`、逻辑立即数 `AND/ORR/EOR/ANDS`（位掩码立即数编码 N:immr:imms）、位域 `SBFM/BFM/UBFM` 及全部别名（`ASR/LSL/LSR/SXTB/SXTH/SXTW/UXTB/UXTH/SBFX/UBFX/SBFIZ/UBFIZ/BFI/BFXIL`）、`EXTR`（`ROR` 立即数）。
- **寄存器数据处理**：移位寄存器与扩展寄存器形式的 `ADD/ADDS/SUB/SUBS`；`AND/BIC/ORR/ORN/EOR/EON/ANDS/BICS`（含 `MOV/MVN/TST`）；`ADC/ADCS/SBC/SBCS`（`NGC/NGCS`）；`CCMN/CCMP`（寄存器与立即数）；`CSEL/CSINC/CSINV/CSNEG`（`CSET/CSETM/CINC/CINV/CNEG`）；`RBIT/REV16/REV32/REV/CLZ/CLS`；`UDIV/SDIV`（除以 0 结果为 0，`INT_MIN / -1 = INT_MIN`）；`LSLV/LSRV/ASRV/RORV`；`MADD/MSUB/SMADDL/SMSUBL/UMADDL/UMSUBL/SMULH/UMULH`（`MUL/MNEG/SMULL/UMULL`）。
- 以上均包括 32 位（W 寄存器）形式：写 W 寄存器时高 32 位清零。
- **分支**：`B`、`BL`、`B.cond`（全部 16 个条件码）、`CBZ/CBNZ`、`TBZ/TBNZ`、`BR`、`BLR`、`RET`。
- **访存**：`LDR/STR`（B/H/W/X）与符号扩展 `LDRSB/LDRSH/LDRSW`；寻址方式：无符号缩放偏移、非缩放偏移（`LDUR/STUR`）、前变址、后变址、寄存器偏移（`LSL/UXTW/SXTW/SXTX`，可缩放）、字面量（`LDR Xt, label`、`LDRSW`）；`LDP/STP`（W/X，有符号偏移/前变址/后变址）、`LDPSW`；`PRFM`（按 NOP 处理）。
- **独占与有序访存**：`LDXR/STXR`、`LDAXR/STLXR`（B/H/W/X）、`LDAR/STLR`、`LDAPR`、`CLREX`。单核下独占监视器只需要记录“最近一次 LDXR 的地址”，`STXR` 成功返回 0。
- **LSE 原子**：`LDADD/LDCLR/LDEOR/LDSET/LDSMAX/LDSMIN/LDUMAX/LDUMIN/SWP/CAS`，含 A/L/AL 变体和 B/H/W/X 宽度，以及 `STADD` 等别名。
- **其他**：`NOP`、`YIELD`、提示空间中的其他编码按 NOP 处理（包括 PAC/BTI 的提示类编码）；`DMB/DSB/ISB`（单核下无副作用）；`HLT #0xF000`。

## 3. sys（系统级）

- **异常**：`SVC`、`HVC #0`（PSCI）、`BRK`、`ERET`、未定义指令、PC/SP 对齐、指令/数据中止、IRQ。向量表偏移：当前 EL 用 SP_EL0 为 0x000、当前 EL 用 SP_ELx 为 0x200、低 EL（AArch64）为 0x400；组内同步 +0x0、IRQ +0x80、FIQ +0x100、SError +0x180。必须正确设置 ELR_EL1、SPSR_EL1、ESR_EL1（EC/IL/ISS）、FAR_EL1（中止时）。
- 用到的 ESR_EL1.EC：0x00 未知/未定义、0x07 FP/SIMD 访问陷入、0x15 SVC、0x16 HVC、0x18 MSR/MRS 陷入、0x19 SVE 访问陷入、0x20/0x21 指令中止（低 EL/同 EL）、0x22 PC 对齐、0x24/0x25 数据中止（低 EL/同 EL）、0x26 SP 对齐、0x3C BRK。IL 位对 32 位指令（包括 EC 0x00）恒为 1。EC 0x07 的 ISS 对 AArch64 指令为 CV = 1、COND = 0b1110（ESR = 0x1FE00000），EC 0x19 的 ISS 为 0（QEMU 6.2 对 EC 0x19 报告 IL = 0，测试不检查这一位）。数据中止的 ISS 至少要有 WnR 和 DFSC。PC 对齐错误（EC 0x22，ELR = FAR = 未对齐的地址）和 SP 对齐检查（SCTLR_EL1.SA/SA0、EC 0x26）按架构实现；参照的 QEMU 6.2 不做这两项检查，所以测试不覆盖。
- **PSTATE 访问**：`MSR DAIFSet/DAIFClr/SPSel, #imm`；`MRS/MSR` NZCV、DAIF、SPSel、CurrentEL、SP_EL0。
- **系统寄存器**：SCTLR_EL1、TCR_EL1、TTBR0_EL1、TTBR1_EL1、MAIR_EL1、VBAR_EL1、ELR_EL1、SPSR_EL1、ESR_EL1、FAR_EL1、PAR_EL1、CPACR_EL1、ZCR_EL1、CONTEXTIDR_EL1、TPIDR_EL0、TPIDRRO_EL0、TPIDR_EL1、CNTKCTL_EL1、通用定时器寄存器（见 platform.md §5）、MIDR_EL1、MPIDR_EL1、ID_AA64*（见 platform.md §1）。可选的性能监视：PMCR_EL0、PMCNTENSET_EL0、PMCCNTR_EL0、PMUSERENR_EL0（emu-11 的性能模型可以通过它们把周期数暴露给软件）。
- **MMU（VMSAv8-64 第一阶段）**：4KB 粒度；TTBR0/TTBR1 按 VA 高位选择；T0SZ/T1SZ 支持 16（48 位，4 级）和 25（39 位，3 级）；L1 1GB 块、L2 2MB 块、L3 4KB 页；属性 AttrIndx（经 MAIR）、AP[2:1]、UXN、PXN、AF、nG、SH；ASID 8 位（TCR.AS = 0）且 TCR.A1 = 0。不实现硬件 AF/脏位更新：AF = 0 的访问产生访问标志错误。错误码 DFSC/IFSC：转换错误 0b0001LL、访问标志错误 0b0010LL、权限错误 0b0011LL（LL 为级别）。
- **TLB 与 cache 维护**：`TLBI VMALLE1(IS)`、`VAE1(IS)`、`VALE1(IS)`、`ASIDE1(IS)`、`VAAE1(IS)`；`IC IALLU(IS)`、`DC CVAC/CIVAC/CVAU/IVAC` 按 NOP 处理；`AT S1E1R/S1E1W/S1E0R/S1E0W`（结果写 PAR_EL1）。软件必须按架构要求在修改页表后执行 TLBI，测试不依赖“残留 TLB 项”。
- **等待**：`WFI`（等待中断）、`WFE/SEV/SEVL`（单核下 WFE 可按 NOP 处理）。

## 4. fp（标量浮点）

- `FMOV`（寄存器、立即数、与通用寄存器互传）、`FADD/FSUB/FMUL/FDIV/FNMUL`、`FMADD/FMSUB/FNMADD/FNMSUB`、`FABS/FNEG/FSQRT`、`FMAX/FMIN/FMAXNM/FMINNM`、`FCMP/FCMPE`（含与 0 比较）、`FCCMP/FCCMPE`、`FCSEL`、`FCVT`（S↔D）、`FCVTZS/FCVTZU/FCVTNS/FCVTNU/FCVTAS/FCVTAU/FCVTMS/FCVTMU/FCVTPS/FCVTPU`（到 W/X）、`SCVTF/UCVTF`、`FRINTN/P/M/Z/A/X/I`。
- 访存：`LDR/STR/LDUR/STUR`（S/D/Q，全部寻址方式）、`LDP/STP`（S/D/Q）。
- `MRS/MSR FPCR, FPSR`：FPCR 实现 RMode [23:22]、FZ [24]、DN [25]；异常陷入使能位读为 0、写入忽略。FPSR 实现累积标志 IOC/DZC/OFC/UFC/IXC/IDC 和 QC。
- 语义按 IEEE 754 加 Arm 规定：NaN 传播（先找信号 NaN 并转为安静 NaN，否则取第一个安静 NaN）；DN = 1 或运算本身产生 NaN 时结果为默认 NaN（单精度 `0x7fc00000`，双精度 `0x7ff8000000000000`）；**舍入前检测下溢（tininess before rounding）**；FZ = 1 时输入和输出的非规格化数冲刷为 0（输入冲刷置 IDC）。x86 宿主 FPU 在这些地方与 Arm 不同，emu-12 的讲义讨论了几种实现办法。

## 5. neon（Advanced SIMD）

排列：8B/16B/4H/8H/2S/4S/2D，以及标量形式。

- **neon-int**：`MOV/DUP/INS/UMOV/SMOV/MOVI/MVNI`；`ADD/SUB/MUL/MLA/MLS/NEG/ABS`；`SMAX/SMIN/UMAX/UMIN/SMAXP/UMINP/ADDP`；归约 `ADDV/SMAXV/SMINV/UMAXV/UMINV/SADDLV/UADDLV`；`AND/ORR/EOR/BIC/ORN/NOT/BSL/BIT/BIF`；比较 `CMEQ/CMGT/CMGE/CMHI/CMHS/CMTST`（含与 0 比较）；移位 `SHL/SSHR/USHR/SRSHR/URSHR/SSHL/USHL/SHRN/RSHRN/SSHLL/USHLL`（`SXTL/UXTL`）；窄化与饱和 `XTN/SQXTN/UQXTN/SQXTUN/SQADD/UQADD/SQSUB/UQSUB`；拓宽 `SADDL/UADDL/SSUBL/USUBL/SMULL/UMULL/SMLAL/UMLAL/SADDW/UADDW`（含 `2` 后缀）；`SDOT/UDOT`；`CNT/CLZ/REV16/REV32/REV64/RBIT`；置换 `EXT/ZIP1/ZIP2/UZP1/UZP2/TRN1/TRN2/TBL/TBX`。
- **neon-fp**（单/双精度）：`FADD/FSUB/FMUL/FDIV/FMLA/FMLS/FABS/FNEG/FSQRT/FMAX/FMIN/FMAXNM/FMINNM/FADDP/FMAXV/FMINV/FMAXNMV/FMINNMV`；`FCMEQ/FCMGT/FCMGE`（含与 0 比较）；`FCVTZS/FCVTZU/SCVTF/UCVTF/FRINT*`（向量形式）；`FCVTL/FCVTN`（S↔D）；按元素乘 `FMUL/FMLA (by element)`。
- **访存**：`LD1/ST1`（1–4 个寄存器）、`LD2/LD3/LD4/ST2/ST3/ST4`（交织）、`LD1R`、单元素 `LD1/ST1 (lane)`、`LDR/STR Q`、`LDP/STP Q`，含后变址形式。

## 6. sve2（SVE 与 SVE2）

- **sve-int**：
  - 谓词：`PTRUE/PTRUES/PFALSE`、`WHILELT/WHILELO/WHILELE/WHILELS/WHILEGE/WHILEGT/WHILEHI/WHILEHS`、`WHILERW/WHILEWR`、`PTEST`、谓词逻辑 `AND/BIC/EOR/ORR/NOT/SEL`（含 S 后缀设置标志）、`PFIRST/PNEXT`、`BRKA/BRKB`、`CNTP`、`RDFFR/SETFFR/WRFFR`。标志：N = 第一个活动元素为真，Z = 无活动元素为真，C = 最后一个活动元素不为真，V = 0（对应 `B.FIRST/B.NFRST/B.NONE/B.ANY/B.LAST/B.NLAST` 等条件别名）。
  - 计数：`CNTB/H/W/D`、`INC/DEC B/H/W/D`（标量与向量）、`INCP/DECP`、`ADDVL/ADDPL/RDVL`。
  - 整数运算：`ADD/SUB`（无谓词与谓词形式）、`MUL/MLA/MLS`、`SMAX/SMIN/UMAX/UMIN`、`ABS/NEG`、`SDIV/UDIV`（S/D）、`AND/ORR/EOR/BIC`、`LSL/LSR/ASR`（立即数与向量）、比较 `CMPEQ/NE/GT/GE/LT/LE/HI/HS/LO/LS`（结果为谓词）、`SEL`、`MOVPRFX`、`DUP`（标量/立即数/元素）、`INDEX`、`CPY`。
  - 归约：`UADDV/SADDV`、`SMAXV/UMAXV/SMINV/UMINV`、`ANDV/ORV/EORV`。
  - 置换：`ZIP1/ZIP2/UZP1/UZP2/TRN1/TRN2`、`REV`、`TBL`（含 SVE2 双寄存器形式）、`TBX`、`EXT`、`SPLICE`、`COMPACT`、`SUNPKLO/SUNPKHI/UUNPKLO/UUNPKHI`、`INSR`、`LASTA/LASTB/CLASTA/CLASTB`。
  - SVE2 新增：`SQADD/UQADD/SQSUB/UQSUB`（谓词形式）、`SADDLB/SADDLT/UADDLB/UADDLT`、`SMULLB/SMULLT/UMULLB/UMULLT`、`SHRNB/SHRNT/SQXTNB/SQXTNT/UQXTNB/UQXTNT`、`SQDMULH/SQRDMULH`、`SRSHL/URSHL`、`EOR3/BCAX/BSL`、`MATCH/NMATCH`、`HISTCNT/HISTSEG`、`ADDP/SMAXP/UMAXP`、`SABA/UABA`、`SADALP/UADALP`、`CADD`。
- **sve-fp**（单/双精度）：`FADD/FSUB/FMUL/FDIV/FMLA/FMLS/FMAD/FMSB/FNMLA/FNMLS`（谓词）、`FADD/FSUB/FMUL`（无谓词）、`FABS/FNEG/FSQRT/FMAX/FMIN/FMAXNM/FMINNM`、`FCMEQ/FCMNE/FCMGT/FCMGE/FCMLT/FCMLE/FCMUO`、`FCVT/FCVTZS/FCVTZU/SCVTF/UCVTF/FRINT*`、归约 `FADDV/FADDA/FMAXV/FMINV/FMAXNMV/FMINNMV`、`FDUP/FCPY`。
- **访存**：连续 `LD1B/H/W/D`、`LD1SB/SH/SW`、`ST1B/H/W/D`（标量加立即数 `#imm, MUL VL` 与标量加标量形式）；`LD1RB/H/W/D`、`LD1RQB/W`；first-fault `LDFF1*` 与 non-fault `LDNF1*`（配合 FFR）；gather/scatter `LD1W/ST1W` 等（向量加标量偏移、标量加向量偏移，含 SXTW/UXTW 与缩放）；结构 `LD2/LD3/LD4`、`ST2/ST3/ST4`；`LDR/STR`（Z 与 P 寄存器，`#imm, MUL VL`，OS 保存上下文要用）。
- **向量长度**：裸机 SVE 测试默认 VL = 256（启动代码写 ZCR_EL1），另有一组与 VL 无关的测试在 128、512、2048 位下各跑一次；用户态测试用 `prctl(PR_SVE_SET_VL)` 或 QEMU 的 `sve-default-vector-length` 设置。Vn 是 Zn 的低 128 位：写 V 寄存器（NEON/标量 FP）时 Zn 的高位清零。

## 7. 编译器与参考构建的约束

- 参考构建按特性级别限制 clang（见 `tools/onetest/toolchain.py`）：`mini/int/sys` 用 `-march=armv9-a -mgeneral-regs-only`，`fp` 用 `-march=armv9-a+nosimd+nosve`，`neon` 用 `-march=armv9-a+nosve`，`sve2` 用 `-march=armv9-a+sve2`。浮点实验之前的一切构建都不会出现 FP/SIMD 指令。
- clang 在 `neon/sve2` 级别生成的代码可能用到本文件之外的指令。`make golden` 会把参考构建实际用到的助记符统计到 `tests/cc/insn-report.txt`，one-emu 想跑这些程序就要实现清单里的指令。
- one-llc 在某个特性级别下只能生成该级别允许的指令。
