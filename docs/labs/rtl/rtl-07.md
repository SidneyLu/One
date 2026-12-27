# rtl-07 存储层次：总线、指令/数据 cache、MMIO

> SystemVerilog 处理器 one-cpu · 阶段二：内核与编译器 · 前置：[rtl-05](../rtl/rtl-05.md)

## 目标

- 设计一个简单的握手总线（valid/ready），把取指和访存接到 I-cache、D-cache
- 主存由测试平台的 DPI 内存充当并加上延迟
- 外设访问不经过 cache

## 阅读

- Computer Organization and Design ARM Edition 第 5 章
- AMBA AXI 规范中握手的概念（不必实现完整 AXI）

## 规格与接口

- 0x4000_0000 以下为外设空间，直接调用 `one_mmio_read/write`，并在提交时置 MMIO 标志
- cache 可以是直接映射、写回写分配

## 建议步骤

1. 把访存改成“请求-响应”接口，允许多周期
2. 实现直接映射 I-cache，再实现写回 D-cache
3. 给主存模型加可配置延迟，观察 IPC 变化
4. 确认 UART 输出仍然正确

## 验收

```sh
make test LAB=rtl-07
```

运行以下测试：

- `tests/isa/int`，开关 `PLATFORM=rtl`
- `tests/isa/sys`（筛选 `/uart`），开关 `PLATFORM=rtl`

## 思考题

- 写回 cache 在什么时候必须把脏行写回？
- 为什么 MMIO 读绝不能被投机执行？

## 笔记

`make note LAB=rtl-07` 生成 [notes/rtl/rtl-07.md](../../../notes/rtl/rtl-07.md)。
