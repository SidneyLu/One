// brk, mmap and munmap.
#include "rt.h"

int main(void) {
    long cur = rt_syscall(214, 0, 0, 0, 0, 0, 0);
    long grown = rt_syscall(214, cur + 65536, 0, 0, 0, 0, 0);
    printf("brk grows: %s\n", grown == cur + 65536 ? "yes" : "no");
    char *heap = (char *)cur;
    for (int i = 0; i < 65536; i++)
        heap[i] = (char)i;
    long sum = 0;
    for (int i = 0; i < 65536; i++)
        sum += (unsigned char)heap[i];
    printf("brk memory sum=%ld\n", sum);

    long len = 1 << 20;
    long addr = rt_syscall(222, 0, len, 3 /* PROT_READ|PROT_WRITE */, 0x22 /* MAP_PRIVATE|MAP_ANONYMOUS */, -1, 0);
    printf("mmap ok: %s\n", addr > 0 && (addr & 4095) == 0 ? "yes" : "no");
    unsigned *words = (unsigned *)addr;
    int zero = 1;
    for (long i = 0; i < len / 4; i++)
        if (words[i])
            zero = 0;
    printf("mmap zero-filled: %s\n", zero ? "yes" : "no");
    for (long i = 0; i < len / 4; i++)
        words[i] = (unsigned)(i * 2654435761u);
    unsigned long h = 0;
    for (long i = 0; i < len / 4; i++)
        h = h * 31 + words[i];
    printf("mmap hash=%lx\n", h);
    printf("munmap=%ld\n", rt_syscall(215, addr, len, 0, 0, 0, 0));
    return 0;
}
