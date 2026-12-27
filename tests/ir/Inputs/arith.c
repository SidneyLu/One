int printf(const char *fmt, ...);

static int sdiv(int a, int b) { return a / b; }
static unsigned udiv(unsigned a, unsigned b) { return a / b; }

int main(void) {
    int a = 1234567, b = -89;
    long la = 0x123456789abcL, lb = -77;
    unsigned u = 0xf0f0f0f0u;
    printf("%d %d %d %d\n", a + b, a - b, a * b, sdiv(a, b));
    printf("%d %d %u %u\n", a % b, -a % 7, udiv(u, 7u), u % 1000u);
    printf("%ld %ld %ld\n", la * lb, la / lb, la % 1000);
    printf("%x %x %x %x\n", u & 0xffff, u | 0xf, u ^ 0x12345678u, ~u);
    printf("%x %x %d %d\n", u >> 4, u << 3, b >> 2, (int)(u >> 28));
    printf("%d %d %d\n", a > b, (unsigned)b > (unsigned)a, (a & 1) ? 10 : 20);
    long acc = 1;
    for (int i = 1; i <= 20; i++)
        acc = acc * 3 + i;
    printf("%ld\n", acc);
    return 0;
}
