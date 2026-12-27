# toolchain/lib/object

对应 LLVM：llvm/lib/Object。首次出现在 [tc-01](../../../docs/labs/tc/tc-01.md)。

ELF64 读写：节、符号、重定位、程序头；one-objdump、one-readelf、one-ld、one-emu 共用。

这里的 `.c` 文件会被编进 `build/toolchain/libonetc.a`，所有 `toolchain/tools/*` 都链接它。内部接口由你设计，公共头文件放在 `toolchain/include/`。代码只能用 OneC 子集（见 docs/spec/onec.md），这样 tc-14 才能自举。
