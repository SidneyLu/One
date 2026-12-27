/* Prototypes, extern and static: internal linkage, static locals, block-scope extern,
 * tentative definitions. */
int putint(int v);
int putstr(const char *s);
int putnl(void);
int putch(int c);

extern int shared;
static int hidden = 3;
int counter(void);
static int helper(int, int);
int tentative;
int tentative;
int tentative = 5;

int counter(void) {
    static int calls;
    static int base = 100;
    calls++;
    base += calls;
    return base;
}

static int helper(int a, int b) {
    return a * hidden + b;
}

int shared = 42;

int uses_extern(void) {
    extern int late;
    return late + shared;
}

int late = 8;

const char *ident(void) {
    static const char text[] = "static const";
    return text;
}

int *static_address(void) {
    static int cell = 1;
    cell *= 3;
    return &cell;
}

int main(void) {
    int i;
    int *p;
    for (i = 0; i < 4; i++) {
        putint(counter());
        putch(32);
    }
    putnl();
    putint(helper(4, 5));
    putch(32);
    hidden = 10;
    putint(helper(4, 5));
    putnl();
    putint(uses_extern());
    putch(32);
    shared = 1;
    putint(uses_extern());
    putnl();
    putstr(ident());
    putnl();
    for (i = 0; i < 3; i++) {
        static int nested = 7;
        int fresh = 7;
        nested *= 2;
        fresh *= 2;
        putint(nested);
        putch(32);
        putint(fresh);
        putch(32);
    }
    putnl();
    p = static_address();
    static_address();
    putint(*p);
    putch(32);
    putint(p == static_address());
    putch(32);
    putint(*p);
    putnl();
    putint(tentative);
    putnl();
    return 0;
}
