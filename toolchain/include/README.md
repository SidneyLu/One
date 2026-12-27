# toolchain/include

工具链各库的公共头文件（相当于 LLVM 的 `include/llvm/`）。建议按库分子目录，例如 `toolchain/include/ir/`、`toolchain/include/mc/`。构建时 `-Itoolchain/include` 和 `-Ibuild/toolchain/gen`（one-tblgen 的生成物）都在搜索路径上。
