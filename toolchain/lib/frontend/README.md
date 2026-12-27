# toolchain/lib/frontend

对应 LLVM：clang/lib/Lex、Parse、Sema、AST、CodeGen。首次出现在 [tc-07](../../../docs/labs/tc/tc-07.md)。

预处理、词法、语法、AST、语义分析、clang 风格诊断，以及 AST 到 LLVM IR 的生成。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
