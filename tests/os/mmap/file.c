#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void) {
    char filebuf[8];
    int fd = open("mapped", O_RDWR | O_CREAT | O_TRUNC, 0644);
    char *p;
    if (fd < 0 || write(fd, "hello???", 8) != 8)
        return 1;
    p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
    if (p == MAP_FAILED)
        return 1;
    if (memcmp(p, "hello???", 8) != 0)
        return 1;
    p[0] = 'H';
    if (lseek(fd, 0, SEEK_SET) != 0 || read(fd, filebuf, 8) != 8)
        return 1;
    printf("%c %c\n", p[0], filebuf[0]);
    munmap(p, 4096);
    close(fd);
    unlink("mapped");
    return 0;
}
