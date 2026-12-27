# toolchain/lib/codegen

对应 LLVM：llvm/lib/CodeGen 与 llvm/lib/Target/AArch64。首次出现在 [tc-09](../../../docs/labs/tc/tc-09.md)。

指令选择、MIR、寄存器分配、栈帧与调用约定、汇编打印与集成汇编器。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
