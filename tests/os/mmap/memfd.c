#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void) {
    int fd = memfd_create("box", 0);
    char *p;
    char *q;
    if (fd < 0 || ftruncate(fd, 4096) != 0)
        return 1;
    p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED)
        return 1;
    memcpy(p, "memfd", 6);
    if (munmap(p, 4096) != 0)
        return 1;
    q = mmap(NULL, 4096, PROT_READ, MAP_SHARED, fd, 0);
    if (q == MAP_FAILED)
        return 1;
    printf("%s\n", q);
    munmap(q, 4096);
    close(fd);
    return 0;
}
