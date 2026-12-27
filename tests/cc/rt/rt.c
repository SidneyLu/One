/* Test runtime (see rt.h). Built with the reference clang: -ffreestanding, no libc. */
#include <stdarg.h>

#include "rt.h"

static char outbuf[4096];
static int outlen;

void rt_flush(void) {
    int off = 0;
    while (off < outlen) {
        long n = rt_syscall(64, 1, (long)(outbuf + off), outlen - off, 0, 0, 0);
        if (n <= 0)
            break;
        off += (int)n;
    }
    outlen = 0;
}

int putch(int c) {
    outbuf[outlen++] = (char)c;
    if (c == '\n' || outlen == (int)sizeof outbuf)
        rt_flush();
    return c;
}

int putnl(void) { return putch('\n'); }

/* Optimizers rewrite printf("x\n") into puts("x") and printf("\n") into putchar('\n'). */
int putchar(int c) { return putch(c); }

int puts(const char *s) {
    putstr(s);
    putch('\n');
    return 0;
}

int putstr(const char *s) {
    while (*s)
        putch(*s++);
    return 0;
}

static void put_unsigned(unsigned long v, unsigned base, int upper, int width, char pad) {
    char tmp[24];
    int n = 0;
    do {
        unsigned d = (unsigned)(v % base);
        tmp[n++] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10);
        v /= base;
    } while (v);
    while (width-- > n)
        putch(pad);
    while (n)
        putch(tmp[--n]);
}

int putulong(unsigned long v) { put_unsigned(v, 10, 0, 0, ' '); return 0; }
int putuint(unsigned v) { return putulong(v); }
int puthex(unsigned long v) { put_unsigned(v, 16, 0, 0, ' '); return 0; }

int putlong(long v) {
    if (v < 0) {
        putch('-');
        put_unsigned(0ul - (unsigned long)v, 10, 0, 0, ' ');
    } else {
        put_unsigned((unsigned long)v, 10, 0, 0, ' ');
    }
    return 0;
}

int putint(int v) { return putlong(v); }

/* printf subset: flags - 0, width, length hh h l ll z, conversions d i u x X c s p % */
int printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            putch(*fmt);
            continue;
        }
        fmt++;
        int left = 0, width = 0, lng = 0;
        char pad = ' ';
        for (; *fmt == '-' || *fmt == '0'; fmt++) {
            if (*fmt == '-')
                left = 1;
            else
                pad = '0';
        }
        for (; *fmt >= '0' && *fmt <= '9'; fmt++)
            width = width * 10 + (*fmt - '0');
        for (; *fmt == 'l' || *fmt == 'z' || *fmt == 'h'; fmt++)
            if (*fmt != 'h')
                lng = 1;
        char buf[32];
        int n = 0;
        unsigned long u = 0;
        int neg = 0;
        switch (*fmt) {
        case 'd':
        case 'i': {
            long v = lng ? va_arg(ap, long) : va_arg(ap, int);
            neg = v < 0;
            u = neg ? 0ul - (unsigned long)v : (unsigned long)v;
            goto number;
        }
        case 'u':
            u = lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
            goto number;
        case 'x':
        case 'X':
        case 'p': {
            int upper = *fmt == 'X';
            if (*fmt == 'p') {
                u = (unsigned long)va_arg(ap, void *);
                buf[n++] = '0';
                buf[n++] = 'x';
            } else {
                u = lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
            }
            char tmp[20];
            int k = 0;
            do {
                unsigned d = (unsigned)(u & 15);
                tmp[k++] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10);
                u >>= 4;
            } while (u);
            while (k)
                buf[n++] = tmp[--k];
            goto emit;
        }
        number: {
            char tmp[24];
            int k = 0;
            do {
                tmp[k++] = (char)('0' + u % 10);
                u /= 10;
            } while (u);
            if (neg)
                buf[n++] = '-';
            if (neg && pad == '0' && !left) { /* zero padding goes after the sign */
                putch('-');
                n = 0;
                width--;
            }
            while (k)
                buf[n++] = tmp[--k];
            goto emit;
        }
        case 'c':
            buf[n++] = (char)va_arg(ap, int);
            goto emit;
        case 's': {
            const char *s = va_arg(ap, const char *);
            int len = (int)strlen(s);
            if (!left)
                for (int i = len; i < width; i++)
                    putch(' ');
            putstr(s);
            if (left)
                for (int i = len; i < width; i++)
                    putch(' ');
            continue;
        }
        case '%':
            putch('%');
            continue;
        default:
            putch('%');
            putch(*fmt);
            continue;
        }
    emit:
        if (!left)
            for (int i = n; i < width; i++)
                putch(pad);
        for (int i = 0; i < n; i++)
            putch(buf[i]);
        if (left)
            for (int i = n; i < width; i++)
                putch(' ');
    }
    va_end(ap);
    return 0;
}

void *memcpy(void *dst, const void *src, unsigned long n) {
    char *d = dst;
    const char *s = src;
    while (n--)
        *d++ = *s++;
    return dst;
}

void *memmove(void *dst, const void *src, unsigned long n) {
    char *d = dst;
    const char *s = src;
    if (d < s) {
        while (n--)
            *d++ = *s++;
    } else {
        while (n--)
            d[n] = s[n];
    }
    return dst;
}

void *memset(void *dst, int c, unsigned long n) {
    unsigned char *d = dst;
    while (n--)
        *d++ = (unsigned char)c;
    return dst;
}

int memcmp(const void *a, const void *b, unsigned long n) {
    const unsigned char *p = a, *q = b;
    for (; n; n--, p++, q++)
        if (*p != *q)
            return *p - *q;
    return 0;
}

int bcmp(const void *a, const void *b, unsigned long n) { return memcmp(a, b, n) != 0; }

unsigned long strlen(const char *s) {
    unsigned long n = 0;
    while (s[n])
        n++;
    return n;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b)
        a++, b++;
    return (unsigned char)*a - (unsigned char)*b;
}

static unsigned char heap[8 << 20] __attribute__((aligned(16)));
static unsigned long heap_used;

void *malloc(unsigned long n) {
    n = (n + 15) & ~15ul;
    if (heap_used + n > sizeof heap)
        return 0;
    void *p = heap + heap_used;
    heap_used += n;
    return p;
}

void free(void *p) { (void)p; }

void exit(int code) {
    rt_flush();
    rt_syscall(94, code, 0, 0, 0, 0, 0);
    for (;;) {
    }
}

void abort(void) {
    putstr("abort\n");
    exit(134);
}
