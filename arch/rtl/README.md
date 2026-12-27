# arch/rtl（one-cpu）

SystemVerilog 实现的 Armv9-A 子集处理器，用 Verilator 仿真。

- `src/`：你的 RTL。顶层模块 `one_cpu_top` 的端口和 DPI 接口见 docs/spec/rtl-interface.md。现在的 `one_cpu_top.sv` 是占位模块，所有 RTL 测试都显示“待完成”；从 docs/labs/rtl/rtl-01.md 开始替换它。
- `sim/`：已提供的测试平台（C++）：内存、最简 UART、半主机、提交日志、看门狗、性能计数，以及与 one-emu 的锁步对拍（`difftest.cpp`）。
- `sim/include/one_dpi.svh`：DPI-C 声明，在需要的模块内部 `` `include `` 它。
- `sim/selftest/`：不是 CPU，只是一个检查测试平台连线的状态机（tests/infra/rtl_harness.py 使用）。

常用命令：

```sh
cmake -G Ninja -S . -B build                            # 在仓库根目录配置
cmake --build build --target rtl                        # 构建 build/rtl/one-cpu-sim
cmake --build build --target rtl-lint                   # verilator --lint-only -Wall
cmake -G Ninja -S . -B build -DVLEN=256 -DDIFFTEST=1 -DTRACE=1
make -C arch/rtl VLEN=256 DIFFTEST=1 TRACE=1            # 同样的参数，转给上面的 CMake 构建
make test LAB=rtl-02                                    # 在 RTL 上跑 mini 指令测试
```
