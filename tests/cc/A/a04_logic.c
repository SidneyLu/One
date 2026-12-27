/* Comparisons, short-circuit evaluation, the conditional and comma operators. */
int putint(int v);
int putnl(void);
int putch(int c);

int calls;

int touch(int v) {
    calls = calls * 10 + v;
    return v;
}

int show(int v) {
    putint(v);
    putch(32);
    return v;
}

int main(void) {
    int a = 3;
    int b = -7;
    long c = 5000000000L;
    show(a < b);
    show(a > b);
    show(a <= 3);
    show(b >= -6);
    show(a == 3);
    show(a != 3);
    show(c > a);
    show(-c < b);
    putnl();
    calls = 0;
    show(touch(0) && touch(1));
    show(touch(2) || touch(3));
    show(touch(0) || touch(4));
    show(touch(5) && touch(0) && touch(6));
    show(calls);
    putnl();
    show(!a);
    show(!!b);
    show(!0);
    show(a > 0 ? 10 : 20);
    show(b > 0 ? 10 : b < -5 ? 30 : 40);
    show((a, b));
    show((touch(7), touch(8), 9));
    show(calls % 100);
    putnl();
    show(a < b == 0);
    show((1 < 2) < 3);
    show((3 > 2) > 1);
    show(a && b || 0);
    show(0 || !b && a);
    putnl();
    return a > b ? 0 : 1;
}
