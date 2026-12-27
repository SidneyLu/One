/* __func__, _Static_assert, volatile, restrict, inline and the attributes OneC accepts:
 * packed, aligned(N), noreturn, unused, weak, section("name"). */
int putint(int v);
int putlong(long v);
int putstr(const char *s);
int putnl(void);
int putch(int c);
void exit(int code) __attribute__((noreturn));

_Static_assert(sizeof(long) == 8, "LP64");
_Static_assert(sizeof(int) == 4 && sizeof(void *) == 8, "ILP32 int, 64-bit pointers");

struct __attribute__((packed)) packed {
    char c;
    int i;
    short s;
};

struct aligned_s {
    char c;
} __attribute__((aligned(16)));

struct holder {
    char c;
    struct aligned_s a;
};

int aligned_var __attribute__((aligned(64))) = 5;
int in_section __attribute__((section(".data.onetest"))) = 11;
__attribute__((weak)) int weak_value = 3;

__attribute__((weak)) int weak_fn(void) {
    return 1;
}

static inline int sq(int x) {
    return x * x;
}

inline static int cube(int x) {
    return x * sq(x);
}

__attribute__((noreturn)) void die(int code) {
    putstr("dying with ");
    putint(code);
    putnl();
    exit(code);
}

int copy(int *restrict d, const int *restrict s, int n) {
    int i;
    for (i = 0; i < n; i++)
        d[i] = s[i] * 2;
    return n;
}

volatile int vcount;

void spin(void) {
    int i;
    for (i = 0; i < 100; i++)
        vcount++;
}

__attribute__((unused)) static int unused_fn(void) {
    return 0;
}

void who(void) {
    putstr(__func__);
    putch(32);
}

int main(void) {
    struct packed p;
    int src[4] = {1, 2, 3, 4};
    int dst[4];
    int unused_local __attribute__((unused));
    const volatile int cv = 9;
    putstr(__func__);
    putch(32);
    who();
    putint((int)sizeof __func__);
    putnl();
    p.c = 'x';
    p.i = 0x12345678;
    p.s = -2;
    putint((int)sizeof(struct packed));
    putch(32);
    putint((int)((char *)&p.i - (char *)&p));
    putch(32);
    putint(p.i == 0x12345678);
    putch(32);
    putint(p.s);
    putnl();
    putint((int)sizeof(struct aligned_s));
    putch(32);
    putint((int)sizeof(struct holder));
    putch(32);
    putint((int)_Alignof(struct aligned_s));
    putch(32);
    putint((int)((long)&aligned_var & 63));
    putnl();
    putint(in_section);
    putch(32);
    putint(weak_value);
    putch(32);
    putint(weak_fn());
    putch(32);
    putint(sq(7));
    putch(32);
    putint(cube(3));
    putnl();
    putint(copy(dst, src, 4));
    putch(32);
    putint(dst[0] + dst[3]);
    putnl();
    spin();
    putint(vcount);
    putch(32);
    putint(cv);
    putnl();
    die(5);
}
