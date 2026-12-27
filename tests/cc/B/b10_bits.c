/* Unsigned bit manipulation: popcount, bit reversal, rotation, CRC-32 and FNV-1a hashes. */
int puthex(unsigned long v);
int putint(int v);
int putulong(unsigned long v);
int putnl(void);
int putch(int c);

unsigned crc_table[256];

void crc_init(void) {
    unsigned i;
    int k;
    for (i = 0; i < 256; i++) {
        unsigned c = i;
        for (k = 0; k < 8; k++)
            c = (c & 1) ? 0xEDB88320U ^ (c >> 1) : c >> 1;
        crc_table[i] = c;
    }
}

unsigned crc32(const char *s) {
    unsigned c = 0xFFFFFFFFU;
    for (; *s; s++)
        c = crc_table[(c ^ (unsigned char)*s) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFU;
}

unsigned fnv1a(const char *s) {
    unsigned h = 2166136261U;
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 16777619U;
    }
    return h;
}

int popcount(unsigned long v) {
    int n = 0;
    while (v) {
        v &= v - 1;
        n++;
    }
    return n;
}

unsigned reverse_bits(unsigned v) {
    unsigned r = 0;
    int i;
    for (i = 0; i < 32; i++) {
        r = (r << 1) | (v & 1);
        v >>= 1;
    }
    return r;
}

unsigned long rotl64(unsigned long v, unsigned n) {
    n &= 63;
    return n ? (v << n) | (v >> (64 - n)) : v;
}

unsigned short bswap16(unsigned short v) {
    return (unsigned short)((v << 8) | (v >> 8));
}

int lowest_set(unsigned long v) {
    int i = 0;
    if (!v)
        return -1;
    while (!(v & 1)) {
        v >>= 1;
        i++;
    }
    return i;
}

int main(void) {
    crc_init();
    puthex(crc32("The quick brown fox jumps over the lazy dog"));
    putch(32);
    puthex(crc32(""));
    putch(32);
    puthex(crc32("123456789"));
    putnl();
    puthex(fnv1a("hello"));
    putch(32);
    puthex(fnv1a("OneC"));
    putnl();
    putint(popcount(0));
    putch(32);
    putint(popcount(0xFFFFFFFFFFFFFFFFUL));
    putch(32);
    putint(popcount(0x8000000000000001UL));
    putch(32);
    putint(popcount(0x5555));
    putnl();
    puthex(reverse_bits(1));
    putch(32);
    puthex(reverse_bits(0x12345678));
    putnl();
    puthex(rotl64(0x8000000000000001UL, 1));
    putch(32);
    puthex(rotl64(0x0123456789abcdefUL, 68));
    putch(32);
    puthex(rotl64(42, 0));
    putnl();
    puthex(bswap16(0xABCD));
    putch(32);
    putint(lowest_set(0x50));
    putch(32);
    putint(lowest_set(0));
    putch(32);
    putint(lowest_set(1UL << 63));
    putnl();
    putulong(~0UL >> 1);
    putch(32);
    putulong((~0UL >> 60) << 60 >> 62);
    putnl();
    return 0;
}
