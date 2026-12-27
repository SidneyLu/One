int printf(const char *fmt, ...);

struct small { int a, b; };
struct pair { long x, y; };
struct big { long v[5]; char tag; };
union pun { unsigned u; unsigned char bytes[4]; };

static struct small make_small(int a, int b) { struct small s = {a, b}; return s; }
static struct pair swap(struct pair p) { struct pair r = {p.y, p.x}; return r; }
static struct big fill(long seed) {
    struct big b;
    for (int i = 0; i < 5; i++)
        b.v[i] = seed * (i + 1);
    b.tag = 'B';
    return b;
}
static long sum_big(struct big b) {
    long s = 0;
    for (int i = 0; i < 5; i++)
        s += b.v[i];
    return s + b.tag;
}

int main(void) {
    struct small s = make_small(3, 4);
    struct pair p = swap((struct pair){10, 20});
    struct big b = fill(7), c;
    c = b;
    c.v[0] = -1;
    union pun u;
    u.u = 0x11223344;
    printf("small=%d,%d pair=%ld,%ld\n", s.a, s.b, p.x, p.y);
    printf("big=%ld copy=%ld tag=%c\n", sum_big(b), sum_big(c), c.tag);
    printf("bytes=%x %x %x %x\n", u.bytes[0], u.bytes[1], u.bytes[2], u.bytes[3]);
    struct small arr[3] = {{1, 2}, {3, 4}, {5, 6}};
    int total = 0;
    for (struct small *it = arr; it < arr + 3; it++)
        total += it->a * it->b;
    printf("total=%d sizeof(big)=%ld\n", total, (long)sizeof(struct big));
    return 0;
}
