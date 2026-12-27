#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

extern long __syscall6(long nr, long a0, long a1, long a2, long a3, long a4, long a5);

int errno = 0;
char **environ = NULL;

/* -------- malloc/free/calloc/realloc (simple free-list over mmap) -------- */

typedef struct blk_hdr {
    size_t size;
    int free;
    struct blk_hdr *next;
} blk_hdr_t;

static blk_hdr_t *heap_head = NULL;

static void *req_pages(size_t bytes) {
    size_t sz = (bytes + 4095UL) & ~4095UL;
    long p = __syscall6(222, 0, (long)sz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p < 0 && p >= -4095) return NULL;
    return (void *)p;
}

void *malloc(size_t size) {
    if (size == 0) size = 1;
    size = (size + 15UL) & ~15UL;
    for (blk_hdr_t *b = heap_head; b; b = b->next) {
        if (b->free && b->size >= size) {
            b->free = 0;
            return (void *)(b + 1);
        }
    }
    size_t total = sizeof(blk_hdr_t) + size;
    if (total < 65536) total = 65536;
    total = (total + 4095UL) & ~4095UL;
    blk_hdr_t *b = (blk_hdr_t *)req_pages(total);
    if (!b) return NULL;
    b->size = total - sizeof(blk_hdr_t);
    b->free = 0;
    b->next = heap_head;
    heap_head = b;
    if (b->size >= size + sizeof(blk_hdr_t) + 32) {
        blk_hdr_t *rem = (blk_hdr_t *)((unsigned char *)(b + 1) + size);
        rem->size = b->size - size - sizeof(blk_hdr_t);
        rem->free = 1;
        rem->next = heap_head;
        heap_head = rem;
        b->size = size;
    }
    return (void *)(b + 1);
}

void *calloc(size_t nmemb, size_t size) {
    size_t total = nmemb * size;
    void *p = malloc(total);
    if (p) memset(p, 0, total);
    return p;
}

void *realloc(void *ptr, size_t size) {
    if (!ptr) return malloc(size);
    if (size == 0) { free(ptr); return NULL; }
    blk_hdr_t *b = ((blk_hdr_t *)ptr) - 1;
    if (b->size >= size) return ptr;
    void *np = malloc(size);
    if (!np) return NULL;
    memcpy(np, ptr, b->size);
    free(ptr);
    return np;
}

void free(void *ptr) {
    if (!ptr) return;
    blk_hdr_t *b = ((blk_hdr_t *)ptr) - 1;
    b->free = 1;
}

/* -------- exit / atexit / abort -------- */

static void (*atexit_fns[32])(void);
static int atexit_cnt = 0;

int atexit(void (*fn)(void)) {
    if (atexit_cnt >= 32) return -1;
    atexit_fns[atexit_cnt++] = fn;
    return 0;
}

void _Exit(int status) {
    __syscall6(94, status, 0, 0, 0, 0, 0);
    for (;;) {}
}

void exit(int status) {
    while (atexit_cnt > 0) atexit_fns[--atexit_cnt]();
    fflush(NULL);
    _Exit(status);
}

void abort(void) {
    __syscall6(129, __syscall6(172, 0, 0, 0, 0, 0, 0), 6, 0, 0, 0, 0);
    _Exit(134);
}

/* -------- numeric conversions -------- */

static int digit_val(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 100;
}

unsigned long long strtoull(const char *s, char **endptr, int base) {
    const char *p = s;
    while (isspace((unsigned char)*p)) p++;
    int neg = 0;
    if (*p == '-') { neg = 1; p++; }
    else if (*p == '+') p++;
    if (base == 0) {
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
        else if (p[0] == '0') { base = 8; p++; }
        else base = 10;
    } else if (base == 16 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
    }
    const char *start = p;
    unsigned long long acc = 0;
    int ovf = 0;
    unsigned long long cutoff = ULLONG_MAX / (unsigned long long)base;
    unsigned long long cutlim = ULLONG_MAX % (unsigned long long)base;
    for (;;) {
        int d = digit_val((unsigned char)*p);
        if (d >= base) break;
        if (acc > cutoff || (acc == cutoff && (unsigned long long)d > cutlim)) ovf = 1;
        else acc = acc * (unsigned long long)base + (unsigned long long)d;
        p++;
    }
    if (endptr) *endptr = (char *)(p == start ? s : p);
    if (ovf) { errno = ERANGE; return ULLONG_MAX; }
    return neg ? (0ULL - acc) : acc;
}

long long strtoll(const char *s, char **endptr, int base) {
    const char *p = s;
    while (isspace((unsigned char)*p)) p++;
    int neg = 0;
    if (*p == '-') { neg = 1; p++; }
    else if (*p == '+') p++;
    char *ep = NULL;
    unsigned long long v = strtoull(p, &ep, base);
    if (endptr) *endptr = (ep == p) ? (char *)s : ep;
    unsigned long long lim = neg ? ((unsigned long long)LLONG_MAX + 1ULL) : (unsigned long long)LLONG_MAX;
    if (v > lim) { errno = ERANGE; return neg ? LLONG_MIN : LLONG_MAX; }
    return neg ? -(long long)v : (long long)v;
}

long strtol(const char *s, char **endptr, int base) { return (long)strtoll(s, endptr, base); }
unsigned long strtoul(const char *s, char **endptr, int base) { return (unsigned long)strtoull(s, endptr, base); }
int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }

/* -------- qsort / bsearch -------- */

static void swap_bytes(unsigned char *a, unsigned char *b, size_t n) {
    for (size_t i = 0; i < n; i++) { unsigned char t = a[i]; a[i] = b[i]; b[i] = t; }
}

void qsort(void *base, size_t nmemb, size_t size, int (*cmp)(const void *, const void *)) {
    unsigned char *b = (unsigned char *)base;
    if (nmemb < 2) return;
    long i = 0, j = (long)nmemb - 1;
    unsigned char *pivot = (unsigned char *)malloc(size);
    if (!pivot) return;
    memcpy(pivot, b + (nmemb / 2) * size, size);
    while (i <= j) {
        while (cmp(b + (size_t)i * size, pivot) < 0) i++;
        while (cmp(b + (size_t)j * size, pivot) > 0) j--;
        if (i <= j) {
            swap_bytes(b + (size_t)i * size, b + (size_t)j * size, size);
            i++;
            j--;
        }
    }
    free(pivot);
    if (j > 0) qsort(b, (size_t)(j + 1), size, cmp);
    if (i < (long)nmemb) qsort(b + (size_t)i * size, nmemb - (size_t)i, size, cmp);
}

void *bsearch(const void *key, const void *base, size_t nmemb, size_t size, int (*cmp)(const void *, const void *)) {
    const unsigned char *b = (const unsigned char *)base;
    size_t lo = 0, hi = nmemb;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int c = cmp(key, b + mid * size);
        if (c == 0) return (void *)(b + mid * size);
        if (c < 0) hi = mid;
        else lo = mid + 1;
    }
    return NULL;
}

/* -------- env -------- */

static char *own_env[128];
static int own_env_init = 0;

static void init_env(void) {
    if (own_env_init) return;
    own_env_init = 1;
    int i = 0;
    if (environ) {
        while (environ[i] && i < 127) { own_env[i] = environ[i]; i++; }
    }
    own_env[i] = NULL;
    environ = own_env;
}

char *getenv(const char *name) {
    if (!environ) return NULL;
    size_t n = strlen(name);
    for (int i = 0; environ[i]; i++) {
        if (strncmp(environ[i], name, n) == 0 && environ[i][n] == '=') return environ[i] + n + 1;
    }
    return NULL;
}

int setenv(const char *name, const char *val, int overwrite) {
    init_env();
    size_t n = strlen(name), vl = strlen(val);
    for (int i = 0; environ[i]; i++) {
        if (strncmp(environ[i], name, n) == 0 && environ[i][n] == '=') {
            if (!overwrite) return 0;
            char *entry = (char *)malloc(n + vl + 2);
            memcpy(entry, name, n); entry[n] = '='; memcpy(entry + n + 1, val, vl + 1);
            environ[i] = entry;
            return 0;
        }
    }
    int i = 0;
    while (environ[i]) i++;
    if (i >= 127) return -1;
    char *entry = (char *)malloc(n + vl + 2);
    memcpy(entry, name, n); entry[n] = '='; memcpy(entry + n + 1, val, vl + 1);
    environ[i] = entry;
    environ[i + 1] = NULL;
    return 0;
}

int unsetenv(const char *name) {
    init_env();
    size_t n = strlen(name);
    for (int i = 0; environ[i]; i++) {
        if (strncmp(environ[i], name, n) == 0 && environ[i][n] == '=') {
            for (int j = i; environ[j]; j++) environ[j] = environ[j + 1];
            return 0;
        }
    }
    return 0;
}

/* -------- rand -------- */

static unsigned long rand_state = 1;
void srand(unsigned int seed) { rand_state = seed; }
int rand(void) {
    rand_state = rand_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (int)((rand_state >> 33) & RAND_MAX);
}
