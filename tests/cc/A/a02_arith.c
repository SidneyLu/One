/* Arithmetic on int and long: precedence, truncating division, remainders, constants. */
int putint(int v);
int putlong(long v);
int putnl(void);

int show(int v) {
    putint(v);
    putnl();
    return v;
}

long showl(long v) {
    putlong(v);
    putnl();
    return v;
}

int main(void) {
    int a = 17;
    int b = 5;
    int c = -23;
    long big = 3000000000L;
    show(a + b);
    show(a - b);
    show(a * b);
    show(a / b);
    show(a % b);
    show(c / b);
    show(c % b);
    show(c / -b);
    show(c % -b);
    show(-c);
    show(+c);
    show(a + b * c - (a - b) / 3);
    show((a + b) * (c - b));
    show(a * b % 7 + c);
    show(a - b - 3);
    show(a / b / 2);
    showl(big * 3);
    showl(big / 7);
    showl(big % 1000007);
    showl(-big * 5 + 12345);
    showl(a * big);
    showl(9223372036854775807L);
    showl(-9223372036854775807L - 1);
    show(2147483647);
    show(-2147483647 - 1);
    show(0x7fff + 0777 + 10);
    show(0XABCD - 0xabcd);
    showl(0x123456789L * 16);
    showl(1000000LL * 1000000);
    show(100U / 7U);
    return 0;
}
