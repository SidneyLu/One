#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern long __syscall6(long nr, long a0, long a1, long a2, long a3, long a4, long a5);

static long sc_ret(long r) {
    if (r < 0 && r >= -4095) {
        errno = (int)-r;
        return -1;
    }
    return r;
}

/* unistd / fcntl */
ssize_t read(int fd, void *buf, size_t count) { return sc_ret(__syscall6(63, fd, (long)buf, (long)count, 0, 0, 0)); }
ssize_t write(int fd, const void *buf, size_t count) { return sc_ret(__syscall6(64, fd, (long)buf, (long)count, 0, 0, 0)); }
int close(int fd) { return (int)sc_ret(__syscall6(57, fd, 0, 0, 0, 0, 0)); }
off_t lseek(int fd, off_t off, int whence) { return sc_ret(__syscall6(62, fd, off, whence, 0, 0, 0)); }
int pipe2(int p[2], int flags) { return (int)sc_ret(__syscall6(59, (long)p, flags, 0, 0, 0, 0)); }
int pipe(int p[2]) { return pipe2(p, 0); }
int dup(int oldfd) { return (int)sc_ret(__syscall6(23, oldfd, 0, 0, 0, 0, 0)); }
int dup2(int oldfd, int newfd) { return oldfd == newfd ? newfd : (int)sc_ret(__syscall6(24, oldfd, newfd, 0, 0, 0, 0)); }
pid_t fork(void) { return (pid_t)sc_ret(__syscall6(220, SIGCHLD, 0, 0, 0, 0, 0)); }
int execve(const char *path, char *const argv[], char *const envp[]) {
    return (int)sc_ret(__syscall6(221, (long)path, (long)argv, (long)envp, 0, 0, 0));
}
void _exit(int status) { __syscall6(94, status, 0, 0, 0, 0, 0); for (;;) {} }
pid_t getpid(void) { return (pid_t)__syscall6(172, 0, 0, 0, 0, 0, 0); }
pid_t getppid(void) { return (pid_t)__syscall6(173, 0, 0, 0, 0, 0, 0); }
uid_t getuid(void) { return (uid_t)__syscall6(174, 0, 0, 0, 0, 0, 0); }
int chdir(const char *path) { return (int)sc_ret(__syscall6(49, (long)path, 0, 0, 0, 0, 0)); }
char *getcwd(char *buf, size_t size) {
    long r = __syscall6(17, (long)buf, (long)size, 0, 0, 0, 0);
    if (r < 0) { errno = (int)-r; return NULL; }
    return buf;
}
int unlink(const char *path) { return (int)sc_ret(__syscall6(35, AT_FDCWD, (long)path, 0, 0, 0, 0)); }
int rmdir(const char *path) { return (int)sc_ret(__syscall6(35, AT_FDCWD, (long)path, AT_REMOVEDIR, 0, 0, 0)); }
int access(const char *path, int mode) { return (int)sc_ret(__syscall6(48, AT_FDCWD, (long)path, mode, 0, 0, 0)); }
int isatty(int fd) {
    char ws[8];
    return __syscall6(29, fd, 0x5413 /* TIOCGWINSZ */, (long)ws, 0, 0, 0) == 0 ? 1 : 0;
}
int openat(int dirfd, const char *path, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) { va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap); }
    return (int)sc_ret(__syscall6(56, dirfd, (long)path, flags, mode, 0, 0));
}
int open(const char *path, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) { va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap); }
    return (int)sc_ret(__syscall6(56, AT_FDCWD, (long)path, flags, mode, 0, 0));
}
int fcntl(int fd, int cmd, ...) {
    va_list ap; va_start(ap, cmd); long arg = va_arg(ap, long); va_end(ap);
    return (int)sc_ret(__syscall6(25, fd, cmd, arg, 0, 0, 0));
}

/* sys/stat */
int fstat(int fd, struct stat *st) { return (int)sc_ret(__syscall6(80, fd, (long)st, 0, 0, 0, 0)); }
int stat(const char *path, struct stat *st) { return (int)sc_ret(__syscall6(79, AT_FDCWD, (long)path, (long)st, 0, 0, 0)); }
int lstat(const char *path, struct stat *st) { return (int)sc_ret(__syscall6(79, AT_FDCWD, (long)path, (long)st, AT_SYMLINK_NOFOLLOW, 0, 0)); }
int mkdir(const char *path, mode_t mode) { return (int)sc_ret(__syscall6(34, AT_FDCWD, (long)path, mode, 0, 0, 0)); }

/* sys/wait */
pid_t waitpid(pid_t pid, int *status, int options) { return (pid_t)sc_ret(__syscall6(260, pid, (long)status, options, 0, 0, 0)); }
pid_t wait(int *status) { return waitpid(-1, status, 0); }

/* sys/mman */
void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off) {
    long r = __syscall6(222, (long)addr, (long)len, prot, flags, fd, off);
    if (r < 0 && r >= -4095) { errno = (int)-r; return MAP_FAILED; }
    return (void *)r;
}
int munmap(void *addr, size_t len) { return (int)sc_ret(__syscall6(215, (long)addr, (long)len, 0, 0, 0, 0)); }
int mprotect(void *addr, size_t len, int prot) { return (int)sc_ret(__syscall6(226, (long)addr, (long)len, prot, 0, 0, 0)); }

/* signal */
int kill(pid_t pid, int sig) { return (int)sc_ret(__syscall6(129, pid, sig, 0, 0, 0, 0)); }
int raise(int sig) { return kill(getpid(), sig); }

/* dirent */
struct _one_dir {
    int fd;
    unsigned char buf[2048];
    int pos, end;
    struct dirent cur;
};
DIR *fdopendir(int fd) {
    if (fd < 0) return NULL;
    DIR *d = (DIR *)calloc(1, sizeof(DIR));
    if (d) d->fd = fd;
    return d;
}
DIR *opendir(const char *name) {
    int fd = open(name, O_RDONLY | O_DIRECTORY);
    return fd < 0 ? NULL : fdopendir(fd);
}
struct dirent *readdir(DIR *d) {
    if (!d) return NULL;
    if (d->pos >= d->end) {
        long n = __syscall6(61, d->fd, (long)d->buf, sizeof(d->buf), 0, 0, 0);
        if (n <= 0) return NULL;
        d->pos = 0; d->end = (int)n;
    }
    unsigned char *p = d->buf + d->pos;
    unsigned long ino; long off; unsigned short reclen; unsigned char type;
    memcpy(&ino, p + 0, 8);
    memcpy(&off, p + 8, 8);
    memcpy(&reclen, p + 16, 2);
    type = p[18];
    d->cur.d_ino = ino; d->cur.d_off = off; d->cur.d_reclen = reclen; d->cur.d_type = type;
    strncpy(d->cur.d_name, (const char *)(p + 19), 255);
    d->cur.d_name[255] = '\0';
    d->pos += reclen;
    return &d->cur;
}
int closedir(DIR *d) {
    if (!d) return -1;
    int r = close(d->fd);
    free(d);
    return r;
}

/* time */
int clock_gettime(int clk_id, struct timespec *tp) { return (int)sc_ret(__syscall6(113, clk_id, (long)tp, 0, 0, 0, 0)); }
int nanosleep(const struct timespec *req, struct timespec *rem) { return (int)sc_ret(__syscall6(101, (long)req, (long)rem, 0, 0, 0, 0)); }
time_t time(time_t *tloc) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    if (tloc) *tloc = ts.tv_sec;
    return ts.tv_sec;
}
unsigned int sleep(unsigned int seconds) {
    struct timespec req = {(long)seconds, 0}, rem = {0, 0};
    return nanosleep(&req, &rem) == 0 ? 0 : (unsigned int)rem.tv_sec;
}
int usleep(unsigned int usec) {
    struct timespec req = {(long)(usec / 1000000), (long)(usec % 1000000) * 1000};
    return nanosleep(&req, NULL);
}
static int is_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0); }
struct tm *gmtime_r(const time_t *timep, struct tm *r) {
    static const int mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    long t = *timep;
    long days = t / 86400;
    long rem = t % 86400;
    if (rem < 0) { rem += 86400; days--; }
    r->tm_hour = (int)(rem / 3600);
    rem %= 3600;
    r->tm_min = (int)(rem / 60);
    r->tm_sec = (int)(rem % 60);
    r->tm_wday = (int)((days + 4) % 7);
    if (r->tm_wday < 0) r->tm_wday += 7;
    int y = 1970;
    while (days >= (is_leap(y) ? 366 : 365)) { days -= is_leap(y) ? 366 : 365; y++; }
    r->tm_year = y - 1900;
    r->tm_yday = (int)days;
    int m = 0;
    while (m < 12) {
        int md = mdays[m] + (m == 1 && is_leap(y) ? 1 : 0);
        if (days < md) break;
        days -= md; m++;
    }
    r->tm_mon = m;
    r->tm_mday = (int)days + 1;
    r->tm_isdst = 0;
    return r;
}
size_t strftime(char *s, size_t max, const char *fmt, const struct tm *tm) {
    size_t k = 0;
    for (const char *p = fmt; *p && k + 1 < max; p++) {
        if (*p != '%') { s[k++] = *p; continue; }
        p++;
        char tmp[16]; int n = 0;
        if (*p == 'Y') n = snprintf(tmp, sizeof(tmp), "%04d", tm->tm_year + 1900);
        else if (*p == 'm') n = snprintf(tmp, sizeof(tmp), "%02d", tm->tm_mon + 1);
        else if (*p == 'd') n = snprintf(tmp, sizeof(tmp), "%02d", tm->tm_mday);
        else if (*p == 'H') n = snprintf(tmp, sizeof(tmp), "%02d", tm->tm_hour);
        else if (*p == 'M') n = snprintf(tmp, sizeof(tmp), "%02d", tm->tm_min);
        else if (*p == 'S') n = snprintf(tmp, sizeof(tmp), "%02d", tm->tm_sec);
        else { tmp[0] = *p; tmp[1] = '\0'; n = 1; }
        for (int i = 0; i < n && k + 1 < max; i++) s[k++] = tmp[i];
    }
    if (max > 0) s[k] = '\0';
    return k;
}

/* sys/utsname & sys/random */
int uname(struct utsname *buf) { return (int)sc_ret(__syscall6(160, (long)buf, 0, 0, 0, 0, 0)); }
ssize_t getrandom(void *buf, size_t buflen, unsigned int flags) {
    return sc_ret(__syscall6(278, (long)buf, (long)buflen, flags, 0, 0, 0));
}

/* sockets & inet */
int socket(int d, int t, int p) { return (int)sc_ret(__syscall6(198, d, t, p, 0, 0, 0)); }
int socketpair(int d, int t, int p, int sv[2]) { return (int)sc_ret(__syscall6(199, d, t, p, (long)sv, 0, 0)); }
int bind(int fd, const struct sockaddr *a, socklen_t l) { return (int)sc_ret(__syscall6(200, fd, (long)a, l, 0, 0, 0)); }
int listen(int fd, int bl) { return (int)sc_ret(__syscall6(201, fd, bl, 0, 0, 0, 0)); }
int accept(int fd, struct sockaddr *a, socklen_t *l) { return (int)sc_ret(__syscall6(202, fd, (long)a, (long)l, 0, 0, 0)); }
int connect(int fd, const struct sockaddr *a, socklen_t l) { return (int)sc_ret(__syscall6(203, fd, (long)a, l, 0, 0, 0)); }
int getsockname(int fd, struct sockaddr *a, socklen_t *l) { return (int)sc_ret(__syscall6(204, fd, (long)a, (long)l, 0, 0, 0)); }
int getpeername(int fd, struct sockaddr *a, socklen_t *l) { return (int)sc_ret(__syscall6(205, fd, (long)a, (long)l, 0, 0, 0)); }
ssize_t sendto(int fd, const void *b, size_t n, int f, const struct sockaddr *a, socklen_t l) {
    return sc_ret(__syscall6(206, fd, (long)b, (long)n, f, (long)a, l));
}
ssize_t recvfrom(int fd, void *b, size_t n, int f, struct sockaddr *a, socklen_t *l) {
    return sc_ret(__syscall6(207, fd, (long)b, (long)n, f, (long)a, (long)l));
}
ssize_t send(int fd, const void *b, size_t n, int f) { return sendto(fd, b, n, f, NULL, 0); }
ssize_t recv(int fd, void *b, size_t n, int f) { return recvfrom(fd, b, n, f, NULL, NULL); }
int shutdown(int fd, int how) { return (int)sc_ret(__syscall6(210, fd, how, 0, 0, 0, 0)); }

uint16_t htons(uint16_t x) { return (uint16_t)((x >> 8) | (x << 8)); }
uint16_t ntohs(uint16_t x) { return htons(x); }
uint32_t htonl(uint32_t x) {
    return ((x >> 24) & 0xffu) | ((x >> 8) & 0xff00u) | ((x << 8) & 0xff0000u) | ((x << 24) & 0xff000000u);
}
uint32_t ntohl(uint32_t x) { return htonl(x); }

int inet_aton(const char *cp, struct in_addr *inp) {
    unsigned int a[4] = {0};
    int idx = 0;
    const char *p = cp;
    while (*p && idx < 4) {
        if (*p < '0' || *p > '9') return 0;
        unsigned int v = 0;
        while (*p >= '0' && *p <= '9') v = v * 10 + (unsigned int)(*p++ - '0');
        if (v > 255) return 0;
        a[idx++] = v;
        if (*p == '.') p++;
        else break;
    }
    if (idx != 4 || *p != '\0') return 0;
    if (inp) inp->s_addr = htonl((a[0] << 24) | (a[1] << 16) | (a[2] << 8) | a[3]);
    return 1;
}
in_addr_t inet_addr(const char *cp) {
    struct in_addr a;
    return inet_aton(cp, &a) ? a.s_addr : INADDR_NONE;
}
char *inet_ntoa(struct in_addr in) {
    static char buf[INET_ADDRSTRLEN];
    uint32_t h = ntohl(in.s_addr);
    snprintf(buf, sizeof(buf), "%u.%u.%u.%u", (h >> 24) & 255, (h >> 16) & 255, (h >> 8) & 255, h & 255);
    return buf;
}
int inet_pton(int af, const char *src, void *dst) {
    if (af != AF_INET) return -1;
    struct in_addr a;
    if (!inet_aton(src, &a)) return 0;
    memcpy(dst, &a, 4);
    return 1;
}
const char *inet_ntop(int af, const void *src, char *dst, socklen_t size) {
    if (af != AF_INET) return NULL;
    const unsigned char *b = (const unsigned char *)src;
    snprintf(dst, size, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    return dst;
}
