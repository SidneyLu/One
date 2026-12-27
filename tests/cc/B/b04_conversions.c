/* Integer promotions, the usual arithmetic conversions, integer constant types, casts. */
int putint(int v);
int putlong(long v);
int putuint(unsigned v);
int putulong(unsigned long v);
int puthex(unsigned long v);
int putnl(void);
int putch(int c);

long widen(int v) {
    return v;
}

unsigned char narrow(int v) {
    return v;
}

int main(void) {
    int si = -1;
    unsigned ui = 1;
    long sl = -1;
    unsigned long ul = 1;
    unsigned char a = 200;
    unsigned char b = 100;
    signed char sa = -100;
    signed char sb = -100;
    unsigned short us = 65535;
    putint(si < ui);
    putint(sl < ui);
    putint(si < (long)ul);
    putint(sl < ul);
    putint(-1 < 0U);
    putint(-1L < 0U);
    putint(-1 < 0UL);
    putnl();
    putint(a + b);
    putch(32);
    putint((unsigned char)(a + b));
    putch(32);
    putint(sa + sb);
    putch(32);
    putint(us + 1);
    putch(32);
    putint(~a);
    putch(32);
    putint(a << 4);
    putch(32);
    putint(-a);
    putnl();
    putint(-ui > 0);
    putch(32);
    putulong(si * ul);
    putch(32);
    putlong(si * 1L);
    putch(32);
    putuint(-5 / 2U);
    putch(32);
    putint(-5 / 2);
    putch(32);
    putlong(-5L % 3);
    putch(32);
    putulong(-5L % 3UL);
    putnl();
    putint((char)-1 == 255);
    putint(sizeof(a + b) == 4);
    putint(sizeof(sl + ui) == 8);
    putint(sizeof('a') == 4);
    putint(sizeof(us * 2) == 4);
    putint(sizeof(ui + 1L) == 8);
    putint(sizeof(a ? sl : si) == 8);
    putnl();
    putint(sizeof(2147483647));
    putint(sizeof(2147483648));
    putint(sizeof(0x7fffffff));
    putint(sizeof(0x80000000));
    putint(sizeof(4294967295));
    putint(sizeof(0xffffffff));
    putint(sizeof(4294967296));
    putint(sizeof(1U));
    putint(sizeof(1UL));
    putint(sizeof(1LL));
    putnl();
    {
        unsigned long big = 0xfedcba9876543210UL;
        unsigned u = big;
        unsigned short h = big;
        unsigned char q = big;
        int i = big;
        short s = big;
        signed char sc = big;
        puthex(u);
        putch(32);
        puthex(h);
        putch(32);
        puthex(q);
        putch(32);
        putint(i);
        putch(32);
        putint(s);
        putch(32);
        putint(sc);
        putnl();
    }
    putlong(widen(-7));
    putch(32);
    putint(narrow(-7));
    putch(32);
    putint(narrow(300));
    putnl();
    {
        int x = 0;
        long addr = (long)&x;
        int *p = (int *)addr;
        unsigned long up = (unsigned long)p;
        *p = 77;
        putint(x);
        putch(32);
        putint((int *)up == &x);
        putch(32);
        putint((long)(char *)p - (long)p);
        putnl();
    }
    {
        long l = 0x100000001L;
        int i = (int)l;
        unsigned char c = (unsigned char)(l + 254);
        putint(i);
        putch(32);
        putint(c);
        putch(32);
        putulong((unsigned long)(unsigned)-2 + 2);
        putch(32);
        putulong((unsigned long)-2 + 2);
        putnl();
    }
    return 0;
}
