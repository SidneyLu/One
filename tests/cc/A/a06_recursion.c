/* Recursion: direct, mutual (needs a declaration), deep, and with many live values. */
int putint(int v);
int putlong(long v);
int putnl(void);

int is_odd(int n);

int is_even(int n) {
    if (n == 0)
        return 1;
    return is_odd(n - 1);
}

int is_odd(int n) {
    if (n == 0)
        return 0;
    return is_even(n - 1);
}

long fib(int n) {
    if (n < 2)
        return n;
    return fib(n - 1) + fib(n - 2);
}

int ack(int m, int n) {
    if (m == 0)
        return n + 1;
    if (n == 0)
        return ack(m - 1, 1);
    return ack(m - 1, ack(m, n - 1));
}

int gcd(int a, int b) {
    return b == 0 ? a : gcd(b, a % b);
}

long hanoi(int n, int from, int to, int via) {
    if (n == 0)
        return 0;
    return hanoi(n - 1, from, via, to) + 1 + hanoi(n - 1, via, to, from);
}

int depth(int n) {
    if (n == 0)
        return 0;
    return 1 + depth(n - 1);
}

long mix(long a, long b, long c, int n) {
    long x = a * 3 + b;
    long y = b * 5 - c;
    long z = c * 7 + a;
    if (n == 0)
        return x + y + z;
    return mix(y % 1000, z % 1000, x % 1000, n - 1) + x - y + z;
}

int main(void) {
    putint(is_even(10));
    putint(is_odd(7));
    putint(is_even(7));
    putnl();
    putlong(fib(30));
    putnl();
    putint(ack(2, 3));
    putnl();
    putint(ack(3, 3));
    putnl();
    putint(gcd(1071, 462));
    putnl();
    putlong(hanoi(20, 1, 3, 2));
    putnl();
    putint(depth(10000));
    putnl();
    putlong(mix(1, 2, 3, 20));
    putnl();
    return 0;
}
