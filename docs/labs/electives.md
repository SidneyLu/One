# 进阶选修大纲

主线 71 个实验完成后（或做到相关部分时），可以从这里选题深入。选修没有自动测试，建议每个选修写一篇笔记，记录设计、实验数据和结论。

| 选修 | 涉及的线 | 内容 | 起点 |
|---|---|---|---|
| SMP 多核 | emu、os | PSCI CPU_ON 启动从核，每核数据（TPIDR_EL1），LSE 原子实现的自旋锁与 MCS 锁，多核调度与负载均衡；one-emu 交错执行多个核 | os-05、emu-08 |
| PAC 与 BTI | emu、tc、os | 指针认证（PACIASP/AUTIASP，QARMA 算法）与分支目标识别（GP 页、BTYPE）；one-cc 生成保护指令，OneOS 打开保护 | emu-07、tc-11 |
| MTE 内存标记 | emu、os、tc | 分配时打标签、访问时检查，用它在 one-libc 的 malloc 中发现越界 | emu-09、tc-05 |
| EL2 小型虚拟机监控器 | emu、os | 实现 EL2 与第二阶段地址转换，在 OneOS 之下再跑一个 OneOS | emu-09 |
| 乱序核时序模型 | emu | 在 one-emu 的性能模型中实现 Tomasulo/ROB/寄存器重命名，研究窗口大小与 IPC 的关系 | emu-11 |
| 动态二进制翻译 | emu | 把热点基本块翻译成 x86-64 机器码执行（JIT），与 emu-17 的解释器比较 | emu-17 |
| RTL 浮点单元 | rtl | 单精度 FADD/FMUL/FMA 的硬件实现，与 one-emu 的软件浮点逐位对拍 | rtl-09、emu-12 |
| RTL 以太网 MAC 与显示控制器 | rtl | 在 RTL 中实现带 DMA 的简化 MAC 与 VGA/帧缓冲扫描输出，用测试平台模拟线路 | rtl-07 |
| 双发射与超标量 | rtl | 在五级流水线基础上做双发射，处理结构冒险与提交顺序 | rtl-06 |
| 写时复制与按需分页 | os | fork 时共享只读页、写时复制；按需装入可执行文件；交换（可选） | os-11 |
| TLS 1.3 | net、tc | ChaCha20-Poly1305、X25519、SHA-256 的实现，用 NEON/SVE2 加速，让 httpd 支持 HTTPS | net-07、tc-13 |
| IPv6 | net | 地址自动配置、NDP、ICMPv6，双栈套接字 | net-04 |
| TrueType 字体光栅化 | gui | 解析 TrueType 轮廓、二次贝塞尔曲线扫描转换、抗锯齿 | gui-01 |
| PNG 解码 | gui | 实现 DEFLATE 解压（Huffman 与 LZ77）与 PNG 过滤器，让图片查看器支持 PNG | gui-06 |
| 拼音输入法 | gui | 输入法框架、候选窗、词库与简单的语言模型 | gui-05 |
| Yosys 综合 | rtl | 用 Yosys 综合 one-cpu，估算面积与关键路径，比较不同微结构 | rtl-05 |
| 链接时优化 | tc | 在 IR 层合并模块再优化（对应 LLVM LTO） | tc-14 |
| 调试信息 | tc、emu | 生成 DWARF 行号表，让 gdb 能按源码行调试 one-cc 编译的程序 | tc-14、emu-05 |
