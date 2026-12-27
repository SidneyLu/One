/* Ordered and unordered comparisons, including NaN. */
#include "rt.h"

static int bits(double a, double b) {
    int lt = a < b;
    int eq = a == b;
    int gt = a > b;
    int le = a <= b;
    int ge = a >= b;
    int ne = a != b;
    return lt | (eq << 1) | (gt << 2) | (le << 3) | (ge << 4) | (ne << 5);
}

static void show(const char *name, int v) {
    putstr(name);
    putch(' ');
    putint(v);
    putnl();
}

int main(void) {
    double nan = 0.0 / 0.0;
    double inf = 1.0 / 0.0;
    show("lt", bits(1.0, 2.0));
    show("eq", bits(2.0, 2.0));
    show("gt", bits(3.0, 2.0));
    show("neg", bits(-1.0, -2.0));
    show("zero", bits(0.0, -0.0));
    show("nan", bits(nan, 1.0));
    show("nann", bits(nan, nan));
    show("self", nan != nan);
    show("inf", bits(inf, 1.0e300));
    show("ninf", bits(-inf, inf));
    return 0;
}
