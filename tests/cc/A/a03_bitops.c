/* Bitwise operators and shifts (right shift of a negative int is arithmetic, as in clang). */
int putint(int v);
int putlong(long v);
int putnl(void);
int putch(int c);

int show2(int x, int y) {
    putint(x);
    putch(32);
    putint(y);
    putnl();
    return 0;
}

int popcount(long v) {
    int n = 0;
    while (v != 0) {
        n = n + (int)(v & 1);
        v = (v >> 1) & 9223372036854775807L;
    }
    return n;
}

int main(void) {
    int a = 0x5a5a;
    int b = 0x0ff0;
    int m = -1000;
    long w = 0x0123456789abcdefL;
    show2(a & b, a | b);
    show2(a ^ b, ~a);
    show2(a << 3, a >> 3);
    show2(m >> 2, m >> 31);
    show2(1 << 30, (1 << 30) >> 29);
    show2(~0, ~m);
    show2(a & ~b, (a | b) ^ (a & b));
    show2(popcount(w), popcount(-1L));
    putlong(w >> 36);
    putnl();
    putlong(w << 4);
    putnl();
    putlong((w >> 8) & 0xffff);
    putnl();
    putlong(-w >> 60);
    putnl();
    show2(7 & 3 | 8, 7 ^ 2 & 3);
    show2(1 << 2 + 1, 64 >> 1 + 1);
    return 0;
}
