// openat/write/lseek/read/fstat/close and error returns (forwarded to the host).
#include "rt.h"

#define AT_FDCWD (-100)

int main(void) {
    long fd = rt_syscall(56, AT_FDCWD, (long)"out.txt", 0102 /* O_RDWR|O_CREAT */, 0644, 0, 0);
    printf("open ok: %s\n", fd >= 3 ? "yes" : "no");
    printf("write=%ld\n", rt_syscall(64, fd, (long)"hello file\n", 11, 0, 0, 0));
    printf("lseek=%ld\n", rt_syscall(62, fd, 0, 0 /* SEEK_SET */, 0, 0, 0));
    char buf[32];
    long n = rt_syscall(63, fd, (long)buf, sizeof buf, 0, 0, 0);
    printf("read=%ld [", n);
    for (long i = 0; i < n; i++)
        putch(buf[i] == '\n' ? '|' : buf[i]);
    printf("]\n");
    long st[16];
    printf("fstat=%ld size=%ld\n", rt_syscall(80, fd, (long)st, 0, 0, 0, 0), st[6]);
    printf("close=%ld\n", rt_syscall(57, fd, 0, 0, 0, 0, 0));
    printf("close again=%ld\n", rt_syscall(57, fd, 0, 0, 0, 0, 0));
    printf("open missing=%ld\n", rt_syscall(56, AT_FDCWD, (long)"no/such/file", 0, 0, 0, 0));
    printf("write stdout=%ld\n", rt_syscall(64, 1, (long)"", 0, 0, 0, 0));
    return 0;
}
