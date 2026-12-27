#include <stddef.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    printf("[%d] [%i] [%u] [%x] [%X] [%o] [%c] [%s] [%%]\n", -42, 42, 3000000000u, 0xbeefu, 0xbeefu, 8u, 'Z', "str");
    printf("[%5d] [%-5d] [%05d] [%+d] [% d] [%+05d]\n", 42, 42, 42, 42, 42, -42);
    printf("[%.3d] [%8.3d] [%-8.3d|] [%.0d]\n", 7, 7, -7, 0);
    printf("[%#x] [%#o] [%#X] [%#x]\n", 255u, 8u, 255u, 0u);
    printf("[%*d] [%-*d] [%.*s]\n", 6, 1, 6, 2, 3, "abcdef");
    printf("[%10s] [%-10s] [%.2s]\n", "right", "left", "truncate");
    printf("[%hhd] [%hhu] [%hd] [%hu]\n", 300, 300, 70000, 70000);
    printf("[%ld] [%lu] [%lx] [%lld] [%llu]\n", -9000000000L, 18000000000UL, 0xfedcba9876543210UL, -1LL, 18446744073709551615ULL);
    printf("[%zu] [%zx] [%td]\n", sizeof(long), (size_t)4096, (ptrdiff_t)-5);
    printf("[%p] [%p]\n", (void *)0x1234, (void *)0xffff000040080000UL);
    char small[8];
    int n = snprintf(small, sizeof small, "%s-%d", "overflowing", 12345);
    printf("snprintf=%d [%s] len=%zu\n", n, small, strlen(small));
    n = snprintf(NULL, 0, "%d", 1000000);
    printf("snprintf-size=%d\n", n);
    char big[64];
    n = sprintf(big, "%c%c%c %3d|%-3d|", 'a', 'b', 'c', 5, 6);
    printf("sprintf=%d [%s]\n", n, big);
    printf("[%d %d %d %d %d %d %d %d %d %d]\n", 1, 2, 3, 4, 5, 6, 7, 8, 9, 10);
    printf("[%s %s %s %s %s %s %s %s %s]\n", "a", "b", "c", "d", "e", "f", "g", "h", "i");
    printf("%s\n", "");
    printf("done\n");
    return 0;
}
