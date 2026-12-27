/* Unions (type punning reads bytes in little-endian order), enums, typedef, anonymous members. */
int putint(int v);
int putlong(long v);
int putstr(const char *s);
int puthex(unsigned long v);
int putnl(void);
int putch(int c);

union word {
    unsigned int u;
    unsigned char bytes[4];
    unsigned short halves[2];
};

enum color { RED, GREEN = 5, BLUE, ALPHA = -2, LAST = BLUE + 10 };

typedef enum color color_t;
typedef unsigned long u64;
typedef struct {
    int tag;
    union {
        long i;
        const char *s;
    } as;
} value_t;

struct shape {
    int kind;
    union {
        int radius;
        struct {
            int w, h;
        };
    };
};

enum { ANON_A = 100, ANON_B };

const char *color_name(color_t c) {
    switch (c) {
    case RED:
        return "red";
    case GREEN:
        return "green";
    case BLUE:
        return "blue";
    case ALPHA:
        return "alpha";
    case LAST:
        return "last";
    }
    return "?";
}

void print_value(value_t v) {
    if (v.tag == 0)
        putlong(v.as.i);
    else
        putstr(v.as.s);
    putch(32);
}

int shape_area(const struct shape *s) {
    if (s->kind == 0)
        return 3 * s->radius * s->radius;
    return s->w * s->h;
}

int main(void) {
    union word w;
    color_t c;
    u64 big = 1;
    value_t vals[3];
    struct shape sh[2];
    int i;
    w.u = 0x11223344;
    puthex(w.bytes[0]);
    putch(32);
    puthex(w.bytes[3]);
    putch(32);
    puthex(w.halves[1]);
    putnl();
    w.bytes[1] = 0xff;
    puthex(w.u);
    putch(32);
    putint((int)sizeof(union word));
    putnl();
    putint(RED);
    putch(32);
    putint(GREEN);
    putch(32);
    putint(BLUE);
    putch(32);
    putint(ALPHA);
    putch(32);
    putint(LAST);
    putch(32);
    putint(ANON_B);
    putch(32);
    putint((int)sizeof(enum color));
    putnl();
    for (c = RED; c <= LAST; c++) {
        const char *n = color_name(c);
        if (n[0] != '?') {
            putstr(n);
            putch(32);
        }
    }
    putstr(color_name(ALPHA));
    putnl();
    c = BLUE;
    putint(c * 2 + GREEN);
    putnl();
    big <<= 40;
    putlong((long)big);
    putnl();
    vals[0].tag = 0;
    vals[0].as.i = -42;
    vals[1].tag = 1;
    vals[1].as.s = "text";
    vals[2] = vals[0];
    vals[2].as.i *= -2;
    for (i = 0; i < 3; i++)
        print_value(vals[i]);
    putnl();
    putint((int)sizeof(value_t));
    putnl();
    sh[0].kind = 0;
    sh[0].radius = 5;
    sh[1].kind = 1;
    sh[1].w = 4;
    sh[1].h = 6;
    putint(shape_area(&sh[0]));
    putch(32);
    putint(shape_area(&sh[1]));
    putch(32);
    putint(sh[1].radius);
    putch(32);
    putint((int)sizeof(struct shape));
    putnl();
    return 0;
}
