/* Passing and returning structures by value (AAPCS64, abi.md section 3): up to 16 bytes in
 * registers, larger ones by reference / through x8, register exhaustion spilling to the stack. */
int putint(int v);
int putlong(long v);
int putnl(void);
int putch(int c);

struct s1 {
    char a;
};
struct s3 {
    char a, b, c;
};
struct s8 {
    int a, b;
};
struct s12 {
    int a, b, c;
};
struct s16 {
    long a, b;
};
struct s24 {
    long a, b, c;
};
struct mixed {
    char c;
    short s;
    int i;
    long l;
};
struct name {
    char text[10];
};
struct big {
    int v[16];
};

struct s1 make1(char a) {
    struct s1 r;
    r.a = a;
    return r;
}

struct s3 make3(char a, char b, char c) {
    struct s3 r;
    r.a = a;
    r.b = b;
    r.c = c;
    return r;
}

struct s12 make12(int a) {
    struct s12 r;
    r.a = a;
    r.b = a * 2;
    r.c = a * 3;
    return r;
}

struct s16 make16(long a, long b) {
    struct s16 r;
    r.a = a;
    r.b = b;
    return r;
}

struct s24 make24(long a) {
    struct s24 r;
    r.a = a;
    r.b = -a;
    r.c = a * a;
    return r;
}

struct big make_big(int seed) {
    struct big r;
    int i;
    for (i = 0; i < 16; i++)
        r.v[i] = seed + i;
    return r;
}

int sum3(struct s3 s) {
    return s.a + s.b + s.c;
}

int sum8(struct s8 s) {
    return s.a * 1000 + s.b;
}

long sum16(struct s16 s) {
    return s.a - s.b;
}

long sum24(struct s24 s) {
    s.a = 0;
    return s.a + s.b + s.c;
}

long sum_mixed(struct mixed m) {
    return m.c + m.s + m.i + m.l;
}

long five16(struct s16 a, struct s16 b, struct s16 c, struct s16 d, struct s16 e) {
    return a.a + b.a * 10 + c.a * 100 + d.a * 1000 + e.a * 10000 + e.b * 100000;
}

long after_regs(long r0, long r1, long r2, long r3, long r4, long r5, long r6, struct s16 s, int last) {
    return r0 + r1 + r2 + r3 + r4 + r5 + r6 + s.a * 100 + s.b * 1000 + last * 10000;
}

int big_sum(struct big b) {
    int i;
    int t = 0;
    for (i = 0; i < 16; i++)
        t += b.v[i];
    b.v[0] = 999;
    return t;
}

int name_len(struct name n) {
    int i = 0;
    while (i < 10 && n.text[i])
        i++;
    return i;
}

struct s16 swap16(struct s16 s) {
    struct s16 r;
    r.a = s.b;
    r.b = s.a;
    return r;
}

int main(void) {
    struct s8 p8 = {7, 42};
    struct s24 b24 = make24(5);
    struct mixed m = {1, 2, 3, 4000000000L};
    struct big b = make_big(10);
    struct name nm = {"hello"};
    struct s16 s = make16(3, 4);
    struct s12 t12 = make12(7);
    putint(make1('A').a);
    putch(32);
    putint(sum3(make3(1, 2, 3)));
    putch(32);
    putint(sum8(p8));
    putch(32);
    putint(t12.a + t12.b + t12.c);
    putnl();
    putlong(sum16(make16(100, 58)));
    putch(32);
    putlong(sum24(b24));
    putch(32);
    putlong(b24.a);
    putch(32);
    putlong(sum_mixed(m));
    putnl();
    putlong(five16(make16(1, 0), make16(2, 0), make16(3, 0), make16(4, 0), make16(5, 6)));
    putnl();
    putlong(after_regs(1, 2, 3, 4, 5, 6, 7, make16(8, 9), 3));
    putnl();
    putint(big_sum(b));
    putch(32);
    putint(b.v[0]);
    putch(32);
    putint(make_big(100).v[15]);
    putnl();
    putint(name_len(nm));
    putch(32);
    putint(nm.text[1]);
    putnl();
    s = swap16(swap16(swap16(s)));
    putlong(s.a);
    putch(32);
    putlong(s.b);
    putnl();
    return 0;
}
