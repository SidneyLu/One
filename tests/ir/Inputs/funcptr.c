int printf(const char *fmt, ...);

typedef long (*binop)(long, long);
static long add(long a, long b) { return a + b; }
static long sub(long a, long b) { return a - b; }
static long mul(long a, long b) { return a * b; }
static binop table[] = {add, sub, mul};

static long fold(const long *v, int n, binop f, long init) {
    for (int i = 0; i < n; i++)
        init = f(init, v[i]);
    return init;
}

static binop pick(int i) { return table[i % 3]; }

int main(void) {
    long v[] = {3, 5, 7, 11};
    for (int i = 0; i < 3; i++)
        printf("fold[%d]=%ld\n", i, fold(v, 4, table[i], i == 2 ? 1 : 0));
    printf("pick=%ld %ld\n", pick(4)(100, 1), pick(5)(6, 7));
    return 0;
}
