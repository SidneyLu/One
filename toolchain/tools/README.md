# toolchain/tools

每个子目录编译成 `build/toolchain/bin/` 下的一个可执行文件，命令行与对应 LLVM 工具的常用选项兼容（见 docs/spec/tool-cli.md）：

| 工具 | 对应 | 实验 |
|---|---|---|
| one-objdump, one-readelf | llvm-objdump, llvm-readelf | tc-01 |
| one-tblgen | llvm-tblgen | tc-02 |
| one-mc | llvm-mc | tc-03 |
| one-ld, one-ar | ld.lld, llvm-ar | tc-04 |
| one-lli | lli | tc-06 |
| one-cc | clang | tc-07, tc-08, tc-14 |
| one-llc | llc | tc-09, tc-11 |
| one-opt | opt | tc-10 |

现在每个 `main.c` 都是占位程序：输出 `ONE_UNIMPLEMENTED` 并以 99 退出，测试把它记为“待完成”。lld 风格的链接器代码可以直接放在 `one-ld/` 里，也可以单独建一个库目录。
