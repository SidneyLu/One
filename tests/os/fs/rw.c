#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void) {
    char buf[16];
    int fd = open("note", O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return 1;
    if (write(fd, "hello", 5) != 5)
        return 1;
    if (lseek(fd, 0, SEEK_SET) != 0)
        return 1;
    if (read(fd, buf, 5) != 5)
        return 1;
    buf[5] = 0;
    close(fd);
    if (unlink("note") != 0)
        return 1;
    printf("%s\n", buf);
    return 0;
}
