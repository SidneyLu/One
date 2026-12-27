# toolchain/lib/transforms

对应 LLVM：llvm/lib/Transforms。首次出现在 [tc-10](../../../docs/labs/tc/tc-10.md)。

Pass Manager 与各优化 pass：mem2reg、SCCP、ADCE、GVN、LICM、SimplifyCFG、InstCombine 子集、内联，以及 tc-13 的循环向量化。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
