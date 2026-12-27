#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
    char buf[4];
    int fd = open("data", O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "abcdefgh", 8) != 8)
        return 1;
    if (lseek(fd, 3, SEEK_SET) != 3 || read(fd, buf, 2) != 2)
        return 1;
    buf[2] = 0;
    if (lseek(fd, 0, SEEK_END) != 8 || write(fd, "Z", 1) != 1)
        return 1;
    close(fd);
    printf("mid %s end %ld\n", buf, (long)lseek(open("data", O_RDONLY), 0, SEEK_END));
    unlink("data");
    return 0;
}
