# toolchain/lib/mc

对应 LLVM：llvm/lib/MC 与 Target/AArch64 的 MCTargetDesc/AsmParser/Disassembler。首次出现在 [tc-03](../../../docs/labs/tc/tc-03.md)。

MCInst、MCStreamer、汇编解析、fixup 与重定位、ELF 目标文件写出、反汇编打印。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
