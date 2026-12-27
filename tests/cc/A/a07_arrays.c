/* One- and two-dimensional arrays, initializers, global and local arrays. */
int putint(int v);
int putlong(long v);
int putnl(void);
int putch(int c);

int primes[10] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29};
long powers[5] = {1, 10, 100};
int grid[3][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}};
int flat[2][3] = {1, 2, 3, 4};
int data[64];
int a[4][4];
int b[4][4];
int c[4][4];
const int squares[] = {0, 1, 4, 9, 16, 25};

int main(void) {
    int i;
    int j;
    int k;
    int local[8] = {8, 7, 6, 5, 4, 3, 2, 1};
    long sum = 0;
    for (i = 0; i < 10; i++)
        sum += primes[i] * (i + 1);
    putlong(sum);
    putnl();
    for (i = 0; i < 5; i++) {
        putlong(powers[i]);
        putch(32);
    }
    putnl();
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++)
            sum += grid[i][j] * (i - j);
    putlong(sum);
    putnl();
    for (i = 0; i < 2; i++)
        for (j = 0; j < 3; j++)
            putint(flat[i][j]);
    putnl();
    /* bubble sort a pseudo-random sequence */
    for (i = 0; i < 64; i++)
        data[i] = (i * 37 + 11) % 64 - 32;
    for (i = 0; i < 64; i++)
        for (j = 0; j + 1 < 64 - i; j++)
            if (data[j] > data[j + 1]) {
                int t = data[j];
                data[j] = data[j + 1];
                data[j + 1] = t;
            }
    for (i = 0; i < 64; i += 9) {
        putint(data[i]);
        putch(32);
    }
    putnl();
    /* matrix multiplication */
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            a[i][j] = i + j;
            b[i][j] = i - j;
        }
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            c[i][j] = 0;
            for (k = 0; k < 4; k++)
                c[i][j] += a[i][k] * b[k][j];
        }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            putint(c[i][j]);
            putch(32);
        }
        putnl();
    }
    for (i = 0; i < 8; i++)
        local[i] = local[i] * local[7 - i];
    for (i = 0; i < 8; i++)
        putint(local[i] % 10);
    putnl();
    putint(squares[5] + squares[3]);
    putnl();
    return 0;
}
