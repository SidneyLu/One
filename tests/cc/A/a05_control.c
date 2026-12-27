/* if/else chains, while, for, do-while, break and continue, nested loops. */
int putint(int v);
int putnl(void);
int putch(int c);

int sieve[200];

int classify(int n) {
    if (n < 0)
        return -1;
    else if (n == 0)
        return 0;
    else if (n < 10)
        return 1;
    else if (n < 100)
        return 2;
    else
        return 3;
}

int collatz(long n) {
    int steps = 0;
    while (n != 1) {
        if (n % 2 == 0)
            n = n / 2;
        else
            n = 3 * n + 1;
        steps++;
    }
    return steps;
}

int main(void) {
    int i;
    int j;
    int count = 0;
    for (i = 2; i < 200; i++)
        sieve[i] = 1;
    for (i = 2; i * i < 200; i++) {
        if (!sieve[i])
            continue;
        for (j = i * i; j < 200; j += i)
            sieve[j] = 0;
    }
    for (i = 0; i < 200; i++) {
        if (sieve[i]) {
            count++;
            if (count > 15)
                break;
            putint(i);
            putch(32);
        }
    }
    putnl();
    putint(classify(-5));
    putint(classify(0));
    putint(classify(7));
    putint(classify(42));
    putint(classify(1000));
    putnl();
    i = 0;
    do {
        putint(collatz(i + 1));
        putch(32);
        i++;
    } while (i < 12);
    putnl();
    i = 100;
    do
        i++;
    while (i < 50);
    putint(i);
    putnl();
    count = 0;
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 10; j++) {
            if (j > i)
                break;
            if ((i + j) % 3 == 0)
                continue;
            count += i * j;
        }
    }
    putint(count);
    putnl();
    for (;;) {
        count--;
        if (count < 1000)
            break;
    }
    putint(count);
    putnl();
    {
        int i = 5;
        int k = 0;
        while (i--)
            k += i;
        putint(k);
        putnl();
    }
    putint(i);
    putnl();
    return 0;
}
