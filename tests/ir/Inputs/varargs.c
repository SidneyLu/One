/* Variadic functions (AAPCS64 va_list): only used by the llc tests, since lli's interpreter
 * does not model the AArch64 va_list layout. */
#include <stdarg.h>
int printf(const char *fmt, ...);

static long sum(int count, ...) {
    va_list ap;
    va_start(ap, count);
    long s = 0;
    for (int i = 0; i < count; i++)
        s += va_arg(ap, long);
    va_end(ap);
    return s;
}

static int mixed(const char *spec, ...) {
    va_list ap, copy;
    va_start(ap, spec);
    va_copy(copy, ap);
    int n = 0;
    for (const char *p = spec; *p; p++) {
        if (*p == 'i')
            n += va_arg(ap, int);
        else if (*p == 'l')
            n += (int)va_arg(ap, long);
        else if (*p == 's')
            n += (int)va_arg(ap, const char *)[0];
    }
    int first = va_arg(copy, int);
    va_end(copy);
    va_end(ap);
    return n * 1000 + first;
}

int main(void) {
    printf("sum3=%ld sum10=%ld\n", sum(3, 1L, 2L, 3L), sum(10, 1L, 2L, 3L, 4L, 5L, 6L, 7L, 8L, 9L, 10L));
    printf("mixed=%d\n", mixed("ilsiiiiiiiii", 5, 100L, "A", 1, 1, 1, 1, 1, 1, 1, 1, 1));
    return 0;
}
