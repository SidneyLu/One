/* A longer computation whose result is the exit code (Adler-32 style checksum over a generated sequence). */
int putlong(long v);
int putnl(void);

int buffer[1000];

long checksum(int n) {
    long a = 1;
    long b = 0;
    int i;
    for (i = 0; i < n; i++) {
        a = (a + buffer[i]) % 65521;
        b = (b + a) % 65521;
    }
    return b * 65536 + a;
}

int main(void) {
    int i;
    long seed = 12345;
    long sum;
    for (i = 0; i < 1000; i++) {
        seed = (seed * 1103515245 + 12345) % 2147483648L;
        buffer[i] = (int)(seed >> 16) % 256;
    }
    sum = checksum(1000);
    putlong(sum);
    putnl();
    return (int)(sum % 256);
}
