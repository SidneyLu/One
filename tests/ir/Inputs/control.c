int printf(const char *fmt, ...);

static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

static const char *classify(int n) {
    switch (n % 7) {
    case 0: return "zero";
    case 1: return "one";
    case 2:
    case 3: return "two-or-three";
    case 5: return "five";
    default: return "other";
    }
}

static int collatz(long n) {
    int steps = 0;
    while (n != 1) {
        n = (n & 1) ? 3 * n + 1 : n / 2;
        steps++;
    }
    return steps;
}

int main(void) {
    printf("fib(20)=%d\n", fib(20));
    for (int i = 0; i < 9; i++)
        printf("%d:%s ", i, classify(i));
    printf("\n");
    int best = 0, arg = 0;
    for (int i = 1; i < 3000; i++) {
        int s = collatz(i);
        if (s > best) {
            best = s;
            arg = i;
        }
    }
    printf("collatz best=%d at %d\n", best, arg);
    int i = 0, total = 0;
again:
    total += i;
    if (++i < 10)
        goto again;
    printf("goto total=%d\n", total);
    do {
        total -= 7;
    } while (total > 0);
    printf("do-while=%d\n", total);
    return 0;
}
