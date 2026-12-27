#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

int main(void) {
    int *p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        return 1;
    if (p[0] != 0)
        return 1;
    p[0] = 0x1234;
    p[100] = -5;
    printf("%d %d\n", p[0], p[100]);
    if (munmap(p, 4096) != 0)
        return 1;
    return 0;
}
