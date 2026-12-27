/* Exact float and double arithmetic. Powers of two stay exact with or without FMA. */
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

static void showd(const char *name, double d) {
    putstr(name);
    putch(' ');
    puthex(dbits(d));
    putnl();
}

static void showf(const char *name, float f) {
    putstr(name);
    putch(' ');
    puthex(fbits(f));
    putnl();
}

int main(void) {
    double a = 3.0;
    double b = 0.5;
    float x = 8.0f;
    float y = 0.25f;
    showd("add", a + b);
    showd("sub", a - b);
    showd("mul", a * b);
    showd("div", a / b);
    showd("neg", -a);
    showd("mix", (a + b) * 4.0 - 2.0);
    showd("assoc", (2.0 * 3.0) + 4.0);
    showf("fadd", x + y);
    showf("fsub", x - y);
    showf("fmul", x * y);
    showf("fdiv", x / y);
    showf("fneg", -x);
    showf("fmix", (x + y) * 2.0f);
    return 0;
}
