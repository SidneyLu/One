# net-07 应用层：HTTP 服务器与客户端、事件驱动

> 计算机网络 · 阶段三：向量、系统服务与网络 · 前置：[net-05](../net/net-05.md)

## 目标

- 写基于 epoll 的事件驱动 HTTP/1.1 服务器 httpd（静态文件）
- 写 HTTP 客户端 wget，以及 nc、traceroute 等工具
- 从 Windows 浏览器访问 OneOS 上的网页（M7）

## 阅读

- RFC 9112（HTTP/1.1）
- The C10K problem（Dan Kegel）

## 规格与接口

- `httpd [端口] [目录]`：默认 80 与 /www
- `wget [-O 文件] URL`：保存到文件或输出到 stdout，打印状态码
- `traceroute 地址`：逐跳打印路由器地址

## 建议步骤

1. 写 httpd：监听、epoll 循环、解析请求、发送文件
2. 写 wget：解析 URL、DNS、发送请求、读取响应
3. 写 traceroute（UDP + ICMP 超时）
4. `make run` 后在浏览器打开 http://localhost:8080/

## 验收

```sh
make test LAB=net-07
```

运行以下测试：

- `tests/net/scenarios`（筛选 `http|wget`）

网络场景（`tests/net/scenarios/*.json`）在 OneOS 里执行命令，并配合宿主一侧的动作（HTTP 服务、TCP 连接）或 netsim 拓扑；格式见 tests/net/README.md。场景用到的命令与输出格式写在本讲义的规格中。

## 思考题

- HTTP 持久连接需要服务器做什么？
- 事件驱动服务器与“每连接一个进程”相比的优缺点？

## 笔记

`make note LAB=net-07` 生成 [notes/net/net-07.md](../../../notes/net/net-07.md)。
