# os/mkfs

宿主机工具：把 `build/os/rootfs/` 打包成 OneOS 文件系统镜像 `build/os/fs.img`（os-07）。命令行：`mkfs -o fs.img --size 64M <rootfs-dir>`，并支持 `--version`（`make image` 用它判断是否已实现）。
