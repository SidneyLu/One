/* Flexible array members and anonymous struct/union members. */
int putint(int v);
int putlong(long v);
int putstr(const char *s);
int putnl(void);
int putch(int c);
void *malloc(unsigned long n);

struct buffer {
    int len;
    char data[];
};

struct samples {
    long count;
    int v[];
};

struct vec {
    union {
        struct {
            int x, y, z;
        };
        int v[3];
    };
};

struct packet {
    int kind;
    union {
        int code;
        long payload;
    };
    struct {
        short lo, hi;
    };
};

struct buffer *make_buffer(const char *s) {
    int n = 0;
    struct buffer *b;
    int i;
    while (s[n])
        n++;
    b = malloc(sizeof(struct buffer) + n + 1);
    b->len = n;
    for (i = 0; i <= n; i++)
        b->data[i] = s[i];
    return b;
}

struct samples *make_samples(int n) {
    struct samples *s = malloc(sizeof *s + n * sizeof s->v[0]);
    int i;
    s->count = n;
    for (i = 0; i < n; i++)
        s->v[i] = i * i - 10;
    return s;
}

int main(void) {
    struct buffer *b = make_buffer("flexible");
    struct samples *s = make_samples(9);
    struct vec v;
    struct packet pk;
    long total = 0;
    int i;
    putint(b->len);
    putch(32);
    putstr(b->data);
    putch(32);
    putint((int)sizeof(struct buffer));
    putch(32);
    putint((int)sizeof(struct samples));
    putnl();
    for (i = 0; i < s->count; i++)
        total += s->v[i];
    putlong(total);
    putnl();
    v.x = 1;
    v.v[1] = 2;
    v.z = v.x + v.y;
    putint(v.v[2]);
    putch(32);
    putint((int)sizeof v);
    putnl();
    pk.kind = 1;
    pk.payload = 0x500000003L;
    pk.lo = -1;
    pk.hi = 7;
    putint(pk.code);
    putch(32);
    putlong(pk.payload);
    putch(32);
    putint(pk.lo + pk.hi);
    putch(32);
    putint((int)sizeof pk);
    putnl();
    return 0;
}
