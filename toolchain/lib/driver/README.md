# toolchain/lib/driver

对应 LLVM：clang/lib/Driver。首次出现在 [tc-14](../../../docs/labs/tc/tc-14.md)。

one-cc 的驱动：解析 clang 兼容选项，串起前端、优化、后端、集成汇编器和链接器。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
