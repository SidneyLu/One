/* Up to eight integer parameters, mixed int/long, argument order, returning long. */
int putint(int v);
int putlong(long v);
int putnl(void);

long weigh8(int a, long b, int c, long d, int e, long f, int g, long h) {
    return a * 1L + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8;
}

int pick(int a, int b, int c, int d, int e, int f, int g, int h) {
    return h * 10000000 + g * 1000000 + f * 100000 + e * 10000 + d * 1000 + c * 100 + b * 10 + a;
}

long chain(long a, long b, long c) {
    return weigh8((int)a, b, (int)c, a + b, (int)(b - c), c * 2, 1, -1);
}

int negsum(int a, int b, int c, int d) {
    return -a - b - c - d;
}

long rotate(long a, long b, long c, long d, long e, long f, long g, long h, int n) {
    if (n == 0)
        return a - b + c - d + e - f + g - h;
    return rotate(h, a, b, c, d, e, f, g, n - 1);
}

int main(void) {
    putlong(weigh8(1, 2, 3, 4, 5, 6, 7, 8));
    putnl();
    putint(pick(1, 2, 3, 4, 5, 6, 7, 8));
    putnl();
    putlong(chain(10, 20, 30));
    putnl();
    putint(negsum(-1, -2, -3, -4));
    putnl();
    putlong(weigh8(-1, -2000000000L, 3, -4, 5, 6000000000L, -7, 8));
    putnl();
    putlong(rotate(1, 2, 3, 4, 5, 6, 7, 8, 3));
    putnl();
    putint(pick(pick(1, 0, 0, 0, 0, 0, 0, 0), 2, 3, 4, 5, 6, 7, 0));
    putnl();
    return 0;
}
