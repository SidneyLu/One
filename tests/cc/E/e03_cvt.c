/* Conversions between integers and floating types. Values stay in range. */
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
    putint((int)1.9);
    putch(' ');
    putint((int)-1.9);
    putch(' ');
    putint((int)3.0);
    putch(' ');
    putlong((long)2147483648.0);
    putnl();
    putint((int)(float)-7.0);
    putch(' ');
    puthex(fbits((float)100000));
    putch(' ');
    puthex(dbits((double)3));
    putch(' ');
    puthex(dbits((double)(float)0.5f));
    putnl();
    putint((int)(5.0 + 0.5));
    putch(' ');
    putint((unsigned)4.2);
    putnl();
    return 0;
}
