#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
    char path[64];
    char buf[64];
    int fd;
    int n;
    snprintf(path, sizeof path, "/proc/%d/stat", (int)getpid());
    fd = open(path, O_RDONLY);
    if (fd < 0)
        return 1;
    n = (int)read(fd, buf, sizeof buf);
    close(fd);
    if (n <= 0)
        return 1;
    fd = open("/proc/meminfo", O_RDONLY);
    if (fd < 0)
        return 1;
    n = (int)read(fd, buf, sizeof buf);
    close(fd);
    printf("stat %d meminfo %d\n", 1, n > 0);
    return 0;
}
