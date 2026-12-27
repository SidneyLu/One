# toolchain/target/aarch64

AArch64 目标描述，相当于 LLVM 的 `llvm/lib/Target/AArch64/*.td` 和目标相关的 C 代码：

- 指令描述（`.td`，由你设计的 TableGen 子集书写）：编码字段、汇编语法、别名、指令选择模式；
- 寄存器描述与调用约定（AAPCS64，见 docs/spec/abi.md）；
- 目标相关的 C 代码（会被编进 libonetc.a）。

one-tblgen 从这里的描述生成 `build/toolchain/gen/*.inc`，生成规则写在 `toolchain/tblgen.cmake` 的 `ONE_TBLGEN_OUTPUTS` 里（见 tc-02）。
