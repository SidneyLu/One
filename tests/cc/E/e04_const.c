/* Decimal and hexadecimal floating constants. */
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
    double hex = 0x1.8p3;     /* 12 */
    double dec = 1.0e2;       /* 100 */
    float half = 0x1.0p-1f;   /* 0.5 */
    float big = 1.5e1f;       /* 15 */
    putint(hex == 12.0);
    putch(' ');
    putint(dec == 100.0);
    putch(' ');
    putint(half == 0.5f);
    putch(' ');
    putint(big == 15.0f);
    putnl();
    puthex(dbits(0.1));
    putch(' ');
    puthex(fbits(0.1f));
    putch(' ');
    puthex(dbits(0x1.0p-2));
    putnl();
    return 0;
}
