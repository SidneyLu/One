/* Function pointers: tables, callbacks, functions returning function pointers, generic sorting. */
int putint(int v);
int putstr(const char *s);
int putnl(void);
int putch(int c);

typedef int (*binop)(int, int);

int add(int a, int b) {
    return a + b;
}

int sub(int a, int b) {
    return a - b;
}

int mul(int a, int b) {
    return a * b;
}

int maxi(int a, int b) {
    return a > b ? a : b;
}

binop ops[] = {add, sub, mul, maxi};
const char *op_names[] = {"add", "sub", "mul", "max"};

int apply(binop f, int a, int b) {
    return f(a, b);
}

int (*select_op(char c))(int, int) {
    switch (c) {
    case '+':
        return add;
    case '-':
        return sub;
    case '*':
        return &mul;
    default:
        return 0;
    }
}

void for_each(int *a, int n, void (*fn)(int *)) {
    int i;
    for (i = 0; i < n; i++)
        fn(&a[i]);
}

void square(int *x) {
    *x = *x * *x;
}

void negate(int *x) {
    *x = -*x;
}

void sort(void *base, unsigned long n, unsigned long size, int (*cmp)(const void *, const void *)) {
    char *b = base;
    unsigned long i;
    unsigned long j;
    unsigned long k;
    for (i = 0; i < n; i++)
        for (j = 0; j + 1 < n - i; j++) {
            char *x = b + j * size;
            char *y = x + size;
            if (cmp(x, y) > 0)
                for (k = 0; k < size; k++) {
                    char t = x[k];
                    x[k] = y[k];
                    y[k] = t;
                }
        }
}

int cmp_int_desc(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    return (x < y) - (x > y);
}

struct pair {
    int key;
    const char *name;
};

int cmp_pair(const void *a, const void *b) {
    return ((const struct pair *)a)->key - ((const struct pair *)b)->key;
}

struct command {
    const char *name;
    int (*fn)(int);
};

int twice(int v) {
    return 2 * v;
}

int inc(int v) {
    return v + 1;
}

int fold(int (*f)(int, int), const int *a, int n, int init) {
    int i;
    for (i = 0; i < n; i++)
        init = (*f)(init, a[i]);
    return init;
}

int main(void) {
    int i;
    int arr[6] = {3, -1, 4, -1, 5, -9};
    struct pair pairs[4] = {{30, "thirty"}, {10, "ten"}, {40, "forty"}, {20, "twenty"}};
    struct command cmds[2] = {{"twice", twice}, {"inc", inc}};
    binop f;
    for (i = 0; i < 4; i++) {
        putstr(op_names[i]);
        putch('=');
        putint(apply(ops[i], 7, 3));
        putch(32);
    }
    putnl();
    putint(select_op('+')(2, 3));
    putch(32);
    putint((*select_op('*'))(4, 5));
    putch(32);
    putint(select_op('?') == 0);
    putch(32);
    f = select_op('-');
    putint(f(10, 4));
    putch(32);
    putint(f == sub);
    putch(32);
    putint(f == &add);
    putnl();
    putint(fold(add, arr, 6, 0));
    putch(32);
    putint(fold(mul, arr, 6, 1));
    putch(32);
    putint(fold(maxi, arr, 6, -100));
    putnl();
    for_each(arr, 6, square);
    for_each(arr, 3, negate);
    for (i = 0; i < 6; i++) {
        putint(arr[i]);
        putch(32);
    }
    putnl();
    sort(arr, 6, sizeof(int), cmp_int_desc);
    for (i = 0; i < 6; i++) {
        putint(arr[i]);
        putch(32);
    }
    putnl();
    sort(pairs, 4, sizeof(struct pair), cmp_pair);
    for (i = 0; i < 4; i++) {
        putstr(pairs[i].name);
        putch(32);
    }
    putnl();
    for (i = 0; i < 2; i++) {
        putstr(cmds[i].name);
        putch(':');
        putint(cmds[i].fn(20));
        putch(32);
    }
    putnl();
    return 0;
}
