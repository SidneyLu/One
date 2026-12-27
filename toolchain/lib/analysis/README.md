# toolchain/lib/analysis

对应 LLVM：llvm/lib/Analysis。首次出现在 [tc-10](../../../docs/labs/tc/tc-10.md)。

支配树、循环信息、别名分析与标量演化的简化版，供优化与向量化使用。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
