/* Globals, const, compound assignment, pre/post increment and decrement, int/long mixing. */
int putint(int v);
int putlong(long v);
int putnl(void);
int putch(int c);

int counter;
long total = 100;
const int limit = 7;
int table[5];

int next(void) {
    return ++counter;
}

int main(void) {
    int x = 10;
    int y;
    long z = 1;
    int i = 0;
    x += 5;
    x -= 3;
    x *= 4;
    x /= 5;
    x %= 7;
    putint(x);
    putnl();
    x = 0x0f;
    x &= 0x3c;
    x |= 0x100;
    x ^= 0x0ff;
    x <<= 2;
    x >>= 1;
    putint(x);
    putnl();
    y = x++;
    putint(y);
    putch(32);
    putint(x);
    putnl();
    y = --x;
    putint(y);
    putch(32);
    putint(x);
    putnl();
    y = x--;
    y = y - x;
    putint(y);
    putnl();
    while (i < limit) {
        z *= 3;
        table[i % 5] += i;
        i++;
    }
    putlong(z);
    putnl();
    for (i = 0; i < 5; i++)
        putint(table[i]);
    putnl();
    total += next();
    total += next() * 10;
    total *= next();
    putlong(total);
    putnl();
    putint(counter);
    putnl();
    x = y = 3;
    x += y += 4;
    putint(x);
    putch(32);
    putint(y);
    putnl();
    z = 2147483647;
    z += 1;
    putlong(z);
    putnl();
    z = x = 65536;
    z = z * x;
    putlong(z);
    putnl();
    return counter;
}
