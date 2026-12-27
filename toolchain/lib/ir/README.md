# toolchain/lib/ir

对应 LLVM：llvm/lib/IR、llvm/lib/AsmParser、Verifier。首次出现在 [tc-06](../../../docs/labs/tc/tc-06.md)。

Module/Function/BasicBlock/Instruction/Value/Use，.ll 文本的解析与打印，Verifier，one-lli 的解释器核心。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
