// uname, getpid, clock_gettime, getrandom and an unknown system call.
#include "rt.h"

int main(void) {
    char uts[6 * 65];
    printf("uname=%ld machine=%s\n", rt_syscall(160, (long)uts, 0, 0, 0, 0, 0), uts + 4 * 65);
    printf("getpid positive: %s\n", rt_syscall(172, 0, 0, 0, 0, 0, 0) > 0 ? "yes" : "no");
    long t1[2], t2[2];
    rt_syscall(113, 1 /* CLOCK_MONOTONIC */, (long)t1, 0, 0, 0, 0);
    for (volatile int i = 0; i < 100000; i++) {
    }
    rt_syscall(113, 1, (long)t2, 0, 0, 0, 0);
    printf("monotonic: %s\n", (t2[0] > t1[0] || (t2[0] == t1[0] && t2[1] >= t1[1])) ? "yes" : "no");
    unsigned char rnd[16];
    printf("getrandom=%ld\n", rt_syscall(278, (long)rnd, 16, 0, 0, 0, 0));
    printf("unknown syscall=%ld\n", rt_syscall(4000, 0, 0, 0, 0, 0, 0));
    return 0;
}
