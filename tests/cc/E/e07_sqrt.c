/* __builtin_sqrt / __builtin_sqrtf. -fno-math-errno keeps them inline (no libm call). */
// ONETEST-CFLAGS: -fno-math-errno
#include "rt.h"

static unsigned long dbits(double d) {
    unsigned long u;
    memcpy(&u, &d, sizeof u);
    return u;
}

static unsigned fbits(float f) {
    unsigned u;
    memcpy(&u, &f, sizeof u);
    return u;
}

int main(void) {
    putint(__builtin_sqrt(4.0) == 2.0);
    putch(' ');
    putint(__builtin_sqrt(0.0) == 0.0);
    putch(' ');
    putint(__builtin_sqrt(1.0) == 1.0);
    putch(' ');
    putint(__builtin_sqrtf(9.0f) == 3.0f);
    putnl();
    puthex(dbits(__builtin_sqrt(2.0)));
    putch(' ');
    puthex(fbits(__builtin_sqrtf(2.0f)));
    putnl();
    return 0;
}
