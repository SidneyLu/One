/* Test runtime for freestanding Linux test programs (tests/cc, tests/emu/user, tests/ir).
 * It is always compiled by the reference clang, so it does not depend on your libc.
 * Stage A-C tests cannot use #include (no preprocessor yet): they declare what they use. */
#ifndef ONE_TEST_RT_H
#define ONE_TEST_RT_H

int putch(int c);
int putnl(void);
int putint(int v);
int putlong(long v);
int putuint(unsigned v);
int putulong(unsigned long v);
int puthex(unsigned long v);
int putstr(const char *s);
int printf(const char *fmt, ...);
int putchar(int c);
int puts(const char *s);

void *memcpy(void *dst, const void *src, unsigned long n);
void *memmove(void *dst, const void *src, unsigned long n);
void *memset(void *dst, int c, unsigned long n);
int memcmp(const void *a, const void *b, unsigned long n);
int bcmp(const void *a, const void *b, unsigned long n);
unsigned long strlen(const char *s);
int strcmp(const char *a, const char *b);
void *malloc(unsigned long n);
void free(void *p);
void exit(int code) __attribute__((noreturn));
void abort(void) __attribute__((noreturn));

/* raw system calls and the initial stack (for tests/emu/user) */
long rt_syscall(long n, long a, long b, long c, long d, long e, long f);
extern unsigned long *rt_initial_sp;

#endif
