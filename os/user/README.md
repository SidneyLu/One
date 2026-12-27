# os/user

OneOS 用户程序：`user/<name>.c` 或 `user/<name>/*.c` 各编成一个程序，安装到磁盘镜像的 `/bin/<name>`。链接 one-libc（tc-05），系统调用遵循 docs/spec/syscalls.md。shell 的行为约定见 os-08 的讲义，测试运行器依赖其中的提示符和 `$?`。
