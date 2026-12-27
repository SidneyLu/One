/* A float argument to a variadic function is promoted to double. */
#include "rt.h"

#include <stdarg.h>

static unsigned long dbits(double d) {
    unsigned long u;
    memcpy(&u, &d, sizeof u);
    return u;
}

static double sum(int n, ...) {
    va_list ap, cp;
    double s = 0.0;
    int i;
    va_start(ap, n);
    va_copy(cp, ap);
    for (i = 0; i < n; i++)
        s += va_arg(cp, double);
    va_end(cp);
    va_end(ap);
    return s;
}

int main(void) {
    double s = sum(4, 1.5, 2.5f, 1.0, 0.0f);
    putint(s == 5.0);
    putch(' ');
    puthex(dbits(s));
    putnl();
    return 0;
}
