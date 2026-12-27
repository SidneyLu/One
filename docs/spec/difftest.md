# 差分测试：自检测试、提交日志与锁步对拍

One 的 CPU 有三层参照：QEMU 是 one-emu 的参照，one-emu 是 one-cpu 的参照。对应三种检查方式，粒度从粗到细。

## 1. 自检测试（结束态签名）

`tests/isa/` 中的裸机测试都是自检的：

- 测试执行一组操作，把结果写进内存中的结果区，最后逐项与期望值比较。期望值来自同一程序在 QEMU 上的运行（`tools/gen` 先用“探测”版本在 QEMU 上取出结果，再生成带期望值的“检查”版本），所以期望值本身就来自参照物。
- 全部通过：通过半主机输出 `PASS` 并以退出码 0 结束；第 k 项（从 1 开始）不一致：输出 `FAIL <用例名>` 并以退出码 k 结束（超过 255 时取 255）。
- 测试只使用其特性标签允许的指令（见 isa-subset.md），比较代码也只用 `mini` 指令，所以 rtl-02 的单周期 CPU 就能跑 mini 测试。
- 每个测试旁边的 `.sig` 文件是探测版本在 QEMU 上打印的原始结果，供调试时对照。

## 2. 提交日志（`one-emu --trace-commit 文件`）

每条执行完的指令一行：

```text
<pc:16位十六进制> <指令:8位十六进制> [<寄存器>=<值> …]
```

- 只列出这条指令改变了的状态：`x0`…`x30`（16 位十六进制）、`sp`（当前 SP）、`nzcv`（1 位十六进制，N 为最高位）、`v0`…`v31`（32 位十六进制，高位在前）、`fpsr`、`fpcr`。
- 发生异常时，下一行的 pc 是异常向量地址；可以额外输出一行 `# exception ec=0x15 elr=… far=…` 作为注释（以 `#` 开头的行比较时忽略）。
- 例子：

  ```text
  0000000040080000 d2800020 x0=0000000000000001
  0000000040080004 f100041f nzcv=6
  ```

## 3. QEMU 单步轨迹对拍（`tools/qemu-trace`）

```sh
python3 tools/qemu-trace build/tests/isa/…/xxx.elf --emu-log emu.log
```

工具用 `qemu-system-aarch64 … -icount shift=4 -singlestep -d cpu,nochain` 运行同一个 ELF（`shift=4` 让 QEMU 每条指令恰好走 16 ns，即通用定时器的一个计数，与 one-emu 的计时方式一致，所以带定时器中断的程序也能逐条对拍），QEMU 在每条指令执行**之前**打印一次完整的寄存器状态；工具把相邻两次状态的差别归到前一条指令上，从 ELF 中读出指令编码，转换成 §2 的格式，然后与 one-emu 的日志逐行比较，报告第一处不一致及前面若干条指令的反汇编。不带 `--emu-log` 时只输出 QEMU 一侧的日志。

## 4. 模拟器库 `one_emu.h`

接口定义见 [arch/emu/include/one_emu.h](../../arch/emu/include/one_emu.h)。语义要点：

- `one_emu_create` 按配置建立一台 One-virt：`ONE_EMU_F_NO_DEVICES` 只有 CPU 和内存（锁步参考实例）；`ONE_EMU_F_DEVICES_ONLY` 只有外设（RTL 的外设提供者），这时 `one_emu_step(e, n)` 表示让外设时间前进 n 个指令时隙。
- `one_emu_reset` 之后的状态符合 platform.md §3。
- `one_emu_step` 执行最多 n 条指令；遇到半主机退出或关机返回 `ONE_EMU_HALTED`，此时 `one_emu_exit_code` 给出退出码。
- `one_emu_get_state`/`one_emu_set_state` 读写 `a64_state_t` 中的全部字段；`set_state` 之后继续执行必须与“本来就处于这个状态”完全一致。
- `one_emu_raise_irq` 让参考实例在执行下一条指令前进入 IRQ 异常（不经过它自己的 GIC），用于和 RTL 同步中断时机。

## 5. RTL 锁步对拍协议（`one-cpu-sim --difftest`）

测试平台同时运行 RTL 和 one-emu 的参考实例：

1. 初始化：同一镜像装进 RTL 的内存和参考实例，两边从同一入口复位。
2. RTL 每提交一条指令就调用一次 DPI 函数 `one_commit`（见 rtl-interface.md）。测试平台在本周期的求值结束之后，按提交顺序逐条处理：
   - 普通指令：参考实例执行一条，然后比较下一条指令的 PC、X0–X30、SP、NZCV，以及 RTL 登记过的向量寄存器；
   - 标记为 `MMIO` 的指令（读了外设）：参考实例照常执行，然后把 RTL 的目的寄存器值复制给参考实例，不做比较，因为外设状态只存在于 RTL 一侧；
   - 半主机指令 `HLT #0xF000`：参考实例不执行，测试平台把参考实例的 PC 加 4 并复制 RTL 的 X0；
   - 标记为 `IRQ` 的提交（RTL 在这条指令之前进入了 IRQ 异常）：先调用 `one_emu_raise_irq` 再执行。
3. 不一致时打印两边的状态差异和最近 16 条提交，以退出码 3 结束。
