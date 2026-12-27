# 网络测试

`tests/net/prog/` 里的程序只用 [libc.md](../../docs/spec/libc.md) 的接口。参照模式在 Linux 上用 glibc 和 `qemu-aarch64` 跑，并和旁边的 `.expected` 比较。在 OneOS 里，测试运行器把程序放进镜像的 `/test/`，用 shell 执行（见 [oneos-contract.md](../../docs/spec/oneos-contract.md)）。

`tests/net/scenarios/*.json` 在 OneOS 里跑。没有参照实现时结果是「待完成」。

## 场景

```json
{
  "net_conf": "dhcp\n",
  "files": {"www/index.html": "../www/index.html"},
  "topology": "../topologies/lossy.json",
  "steps": [
    {"cmd": "ping -c 1 10.0.2.2", "rc": 0, "expect": "1 packets transmitted, 1 received", "timeout": 30},
    {"node": "h1", "cmd": "echo hi", "rc": 0, "expect": "hi"},
    {"sleep": 200},
    {"host": "serve_http", "dir": "../www", "port": 18080},
    {"host": "http_get", "url": "http://127.0.0.1:8080/index.html", "expect": "Hello from One"},
    {"host": "tcp_echo", "port": 5555, "data": "hello\n", "expect": "hello"}
  ]
}
```

- 不写 `topology` 时只启动一台 OneOS，`NET=user`（`10.0.2.15`，网关 `10.0.2.2`）。`net_conf` 写入该镜像的 `/etc/net.conf`，默认 `dhcp`。
- `files` 把场景旁的文件拷进镜像。键是镜像里的相对路径（不要以 `/` 开头）。
- `topology` 见 [net.md](../../docs/spec/net.md) §2。节点可以带 `"extra": ["forward on"]`，这些行追加到该节点的 `/etc/net.conf`。`cmd` 用 `node` 选择节点，缺省是 `oneos`。
- `cmd` 交给 shell。行末 `&` 表示后台运行（契约 §2），用来启动 `echod`、`httpd`、`tcprecv`、`ripd`。`expect` 是对命令输出的正则，`rc` 是退出码。
- `host` 在宿主（WSL）执行：`serve_http` 在 `127.0.0.1:port` 提供 `dir`；`http_get` 访问一个 URL（OneOS 的 80 端口映射到宿主 8080）；`tcp_echo` 连接 `127.0.0.1:port`（OneOS 的 5555 映射到宿主 5555），发出 `data` 并检查回显。

`tcpsend` 结束时的输出必须包含单词 `checksum`，以及字节数。`ping` 的汇总行是 `N packets transmitted, M received`。`host` 的输出是 `名字 has address a.b.c.d`。
