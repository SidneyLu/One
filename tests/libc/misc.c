#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

static jmp_buf env;
static int depth;

static void dive(int n) {
    depth = n;
    if (n == 5)
        longjmp(env, 42);
    dive(n + 1);
}

int main(void) {
    int r = setjmp(env);
    if (r == 0) {
        dive(0);
    }
    printf("longjmp value=%d depth=%d\n", r, depth);
    if (setjmp(env) == 0)
        longjmp(env, 0);
    else
        printf("longjmp(0) returns 1\n");

    errno = 0;
    int fd = open("definitely/missing/file", O_RDONLY);
    printf("open=%d errno=%d\n", fd, errno);
    errno = 0;
    int rc = close(9999);
    int err = errno;
    printf("ENOENT=%d EBADF=%d close-bad=%d errno=%d\n", ENOENT, EBADF, rc, err);

    time_t t = time(NULL);
    printf("time plausible=%d\n", t > 1600000000);
    struct timespec a, b, req = {0, 20000000};
    clock_gettime(CLOCK_MONOTONIC, &a);
    nanosleep(&req, NULL);
    clock_gettime(CLOCK_MONOTONIC, &b);
    long ms = (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000;
    printf("slept>=20ms=%d\n", ms >= 19);
    struct tm tm;
    time_t fixed = 1700000000;
    gmtime_r(&fixed, &tm);
    char when[64];
    strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &tm);
    printf("gmtime=%s\n", when);
    struct utsname u;
    printf("uname=%d machine=%s\n", uname(&u), u.machine);
    unsigned char rnd[16];
    printf("getrandom=%zd\n", getrandom(rnd, sizeof rnd, 0));
    void *blocks[100];
    for (int i = 0; i < 100; i++) {
        blocks[i] = malloc(16 * (i + 1));
        memset(blocks[i], i, 16 * (i + 1));
    }
    int ok = 1;
    for (int i = 0; i < 100; i++)
        for (int j = 0; j < 16 * (i + 1); j++)
            ok &= ((unsigned char *)blocks[i])[j] == i;
    for (int i = 0; i < 100; i += 2)
        free(blocks[i]);
    int *z = calloc(1000, sizeof(int));
    long zsum = 0;
    for (int i = 0; i < 1000; i++)
        zsum += z[i];
    char *g = malloc(10);
    strcpy(g, "grow me");
    g = realloc(g, 100000);
    printf("malloc ok=%d calloc zero=%d realloc kept=[%s]\n", ok, zsum == 0, g);
    char *huge = malloc(16 << 20);
    huge[(16 << 20) - 1] = 1;
    printf("huge=%d\n", huge != NULL);
    return 0;
}
