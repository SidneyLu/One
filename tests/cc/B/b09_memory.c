/* Heap memory through void *: growing arrays, jagged int ** tables, memcpy/memset/memcmp. */
int putint(int v);
int putlong(long v);
int putnl(void);
int putch(int c);
void *malloc(unsigned long n);
void free(void *p);
void *memcpy(void *dst, const void *src, unsigned long n);
void *memset(void *dst, int c, unsigned long n);
int memcmp(const void *a, const void *b, unsigned long n);

int *grow(int *old, int oldn, int newn) {
    int *p = malloc(newn * sizeof(int));
    if (old) {
        memcpy(p, old, oldn * sizeof(int));
        free(old);
    }
    return p;
}

int **pascal(int rows) {
    int **t = malloc(rows * sizeof(int *));
    int r;
    int c;
    for (r = 0; r < rows; r++) {
        t[r] = malloc((r + 1) * sizeof(int));
        t[r][0] = 1;
        t[r][r] = 1;
        for (c = 1; c < r; c++)
            t[r][c] = t[r - 1][c - 1] + t[r - 1][c];
    }
    return t;
}

char *repeat(char ch, int n) {
    char *s = malloc(n + 1);
    memset(s, ch, n);
    s[n] = 0;
    return s;
}

int main(void) {
    int *v = 0;
    int cap = 0;
    int n = 0;
    int i;
    int **t;
    long total = 0;
    char *s;
    unsigned char *bytes;
    for (i = 0; i < 300; i++) {
        if (n == cap) {
            int ncap = cap ? cap * 2 : 4;
            v = grow(v, cap, ncap);
            cap = ncap;
        }
        v[n++] = i * 3 - 100;
    }
    for (i = 0; i < n; i++)
        total += v[i];
    putint(n);
    putch(32);
    putint(cap);
    putch(32);
    putlong(total);
    putnl();
    t = pascal(16);
    for (i = 0; i <= 15; i++) {
        putint(t[15][i]);
        putch(32);
    }
    putnl();
    putint(t[10][5]);
    putnl();
    s = repeat('z', 12);
    putint(s[0] == 'z' && s[11] == 'z' && s[12] == 0);
    putnl();
    bytes = malloc(16);
    for (i = 0; i < 16; i++)
        bytes[i] = (unsigned char)(i * 17);
    putint(memcmp(bytes, bytes + 0, 16));
    putch(32);
    memcpy(bytes + 8, bytes, 4);
    putint(bytes[8] + bytes[9] + bytes[10] + bytes[11]);
    putch(32);
    putint(memcmp(bytes, bytes + 8, 4) == 0);
    putch(32);
    putint(memcmp(bytes, bytes + 4, 4) < 0);
    putnl();
    {
        long *l = malloc(4 * sizeof(long));
        char *raw = (char *)l;
        l[0] = 0x0102030405060708L;
        putint(raw[0]);
        putch(32);
        putint(raw[7]);
        putch(32);
        putint(raw[4] * 256 + raw[5]);
        putnl();
    }
    return 0;
}
