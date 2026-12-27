/* Scalar FP arguments past v7 spill; HFAs travel in consecutive vector registers. */
#include "rt.h"

typedef struct {
    double x, y;
} v2;

typedef struct {
    float a, b, c, d;
} v4;

static unsigned long dbits(double d) {
    unsigned long u;
    memcpy(&u, &d, sizeof u);
    return u;
}

static double sum10(double a, double b, double c, double d, double e, double f, double g, double h,
                    double i, double j) {
    return a + b + c + d + e + f + g + h + i + j;
}

static v2 add2(v2 p, v2 q) {
    v2 r;
    r.x = p.x + q.x;
    r.y = p.y + q.y;
    return r;
}

static v4 add4(v4 p, v4 q) {
    v4 r;
    r.a = p.a + q.a;
    r.b = p.b + q.b;
    r.c = p.c + q.c;
    r.d = p.d + q.d;
    return r;
}

static double dot4(v4 p) { return (double)p.a + (double)p.b + (double)p.c + (double)p.d; }

int main(void) {
    v2 p, q, s;
    v4 f, g, h;
    p.x = 1.0;
    p.y = 2.0;
    q.x = 4.0;
    q.y = 8.0;
    s = add2(p, q);
    f.a = 1.0f;
    f.b = 2.0f;
    f.c = 4.0f;
    f.d = 8.0f;
    g.a = 1.0f;
    g.b = 1.0f;
    g.c = 1.0f;
    g.d = 1.0f;
    h = add4(f, g);
    puthex(dbits(sum10(1, 2, 3, 4, 5, 6, 7, 8, 9, 10)));
    putch(' ');
    puthex(dbits(s.x));
    putch(' ');
    puthex(dbits(s.y));
    putch(' ');
    puthex(dbits(dot4(h)));
    putnl();
    return 0;
}
