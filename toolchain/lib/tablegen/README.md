# toolchain/lib/tablegen

对应 LLVM：llvm/lib/TableGen 与 llvm/utils/TableGen。首次出现在 [tc-02](../../../docs/labs/tc/tc-02.md)。

TableGen 语言子集的解析器与记录模型，以及从 A64 指令描述生成编码/解码/打印/匹配表的后端。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
