# emu-05 libemu 对拍库与 GDB 远程调试桩

> C 模拟器 one-emu · 阶段一：ISA 与工具底座 · 前置：[emu-04](../emu/emu-04.md)

## 目标

- 按 `arch/emu/include/one_emu.h` 把模拟器核心封装成库，供 RTL 测试平台锁步对拍
- 实现 GDB 远程串行协议（RSP），让 `gdb-multiarch` 能连上 one-emu 调试

## 阅读

- arch/emu/include/one_emu.h 与 docs/spec/difftest.md §4、§5
- GDB 文档：Remote Serial Protocol（packets、g/G/m/M/s/c/Z0）
- GDB 的 aarch64 目标描述（org.gnu.gdb.aarch64.core）

## 规格与接口

- 删除 `src/libemu_stub.c`，实现 one_emu.h 的全部函数；`set_state` 之后的执行必须与真实处于该状态时完全一致
- `--gdb tcp:端口`：支持 `?`、`g`、`G`、`m`、`M`、`s`、`c`、`Z0/z0`、`qSupported`、`vCont?`

## 建议步骤

1. 把全局状态收进 `struct one_emu`，让一个进程里能同时存在多个实例
2. 实现 one_emu.h；写一个小的 C 程序调用它，检查 step 之后的状态
3. 实现 RSP 的包收发（`$…#校验和`）和上面列出的命令
4. 用 `gdb-multiarch -ex 'target remote :1234'` 单步一个裸机程序

## 验收

```sh
make test LAB=emu-05
```

运行以下测试：

- `tests/emu/lib`

## 思考题

- 为什么锁步对拍时外设读必须“跳过比较”？
- GDB 的 `g` 包里 aarch64 寄存器的顺序和宽度是怎样的？

## 笔记

`make note LAB=emu-05` 生成 [notes/emu/emu-05.md](../../../notes/emu/emu-05.md)。
