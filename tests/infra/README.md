# tests/infra

测试基础设施自己的测试（`script` 格式：Python 脚本退出码为 0 即通过）。它们只用参照工具，在 `make validate-ref` 中运行，用来确认 netsim、guitest、qemu-trace、OneOS 串口会话和分段编译流水线本身是好的。
