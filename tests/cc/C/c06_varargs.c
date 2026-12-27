/* Variadic functions with the builtins behind stdarg.h (no #include before stage D):
 * integer, long and pointer arguments, more than eight arguments, va_copy, passing a va_list on. */
int putint(int v);
int putlong(long v);
int putstr(const char *s);
int putnl(void);
int putch(int c);

long sum_ints(int count, ...) {
    __builtin_va_list ap;
    long s = 0;
    int i;
    __builtin_va_start(ap, count);
    for (i = 0; i < count; i++)
        s += __builtin_va_arg(ap, int);
    __builtin_va_end(ap);
    return s;
}

long sum_longs(int count, ...) {
    __builtin_va_list ap;
    long s = 0;
    __builtin_va_start(ap, count);
    while (count-- > 0)
        s = s * 3 + __builtin_va_arg(ap, long);
    __builtin_va_end(ap);
    return s;
}

long vsum(int count, __builtin_va_list ap) {
    long s = 0;
    while (count-- > 0)
        s += __builtin_va_arg(ap, int);
    return s;
}

long twice_sum(int count, ...) {
    __builtin_va_list ap;
    __builtin_va_list again;
    long a;
    long b;
    __builtin_va_start(ap, count);
    __builtin_va_copy(again, ap);
    a = vsum(count, ap);
    b = vsum(count, again);
    __builtin_va_end(again);
    __builtin_va_end(ap);
    return a * 1000 + b;
}

void format(const char *fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            putch(*fmt);
            continue;
        }
        fmt++;
        if (*fmt == 'd')
            putint(__builtin_va_arg(ap, int));
        else if (*fmt == 'l')
            putlong(__builtin_va_arg(ap, long));
        else if (*fmt == 's')
            putstr(__builtin_va_arg(ap, const char *));
        else if (*fmt == 'c')
            putch(__builtin_va_arg(ap, int));
        else
            putch(*fmt);
    }
    __builtin_va_end(ap);
}

int count_until_zero(int first, ...) {
    __builtin_va_list ap;
    int n = 0;
    int v = first;
    __builtin_va_start(ap, first);
    while (v != 0) {
        n++;
        v = __builtin_va_arg(ap, int);
    }
    __builtin_va_end(ap);
    return n;
}

int main(void) {
    char c = 'Z';
    short s = -3;
    putlong(sum_ints(3, 1, 2, 3));
    putch(32);
    putlong(sum_ints(0));
    putch(32);
    putlong(sum_ints(12, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12));
    putch(32);
    putlong(sum_ints(2, c, s));
    putnl();
    putlong(sum_longs(4, 1L, 5000000000L, -2L, 7L));
    putch(32);
    putlong(sum_longs(10, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L));
    putnl();
    putlong(twice_sum(5, 10, 20, 30, 40, 50));
    putch(32);
    putlong(twice_sum(9, 1, 1, 1, 1, 1, 1, 1, 1, 1));
    putnl();
    format("int %d long %l str %s char %c pct %%\n", -17, 123456789012L, "abc", 'q');
    format("%s=%d %s=%d %s=%d %s=%d\n", "a", 1, "b", 2, "c", 3, "d", 4);
    putint(count_until_zero(5, 4, 3, 2, 1, 0));
    putch(32);
    putint(count_until_zero(0));
    putnl();
    return 0;
}
