#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
    char path[64];
    char buf[8];
    int fd;
    snprintf(path, sizeof path, "/tmp/onetest-vfs-%d", (int)getpid());
    fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "tmp", 3) != 3)
        return 1;
    if (lseek(fd, 0, SEEK_SET) != 0 || read(fd, buf, 3) != 3)
        return 1;
    buf[3] = 0;
    close(fd);
    if (unlink(path) != 0)
        return 1;
    printf("%s\n", buf);
    return 0;
}
