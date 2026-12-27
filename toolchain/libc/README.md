# toolchain/libc（one-libc）

OneOS 用户程序使用的 C 库（tc-05）。接口范围见 docs/spec/libc.md，系统调用号见 docs/spec/syscalls.md。

- `include/`：头文件；
- `src/crt/`：启动代码，编成 `build/libc/crt1.o`；
- `src/` 其余部分：编成 `build/libc/libc.a`。

它用 `$(XCC)` 为目标机编译，所以同样受替换开关控制：`make libc FE_IMPL=one` 就是用你自己的前端编译 libc。
