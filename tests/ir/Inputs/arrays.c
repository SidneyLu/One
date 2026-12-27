int printf(const char *fmt, ...);

#define N 6
static int grid[N][N];

static void bubble(int *a, int n) {
    for (int i = 0; i < n; i++)
        for (int j = 0; j + 1 < n - i; j++)
            if (a[j] > a[j + 1]) {
                int t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
            }
}

int main(void) {
    int a[N][N], b[N][N], c[N][N];
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            a[i][j] = i + j;
            b[i][j] = i - j;
            grid[i][j] = i * j;
        }
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            c[i][j] = 0;
            for (int k = 0; k < N; k++)
                c[i][j] += a[i][k] * b[k][j];
        }
    long trace = 0;
    for (int i = 0; i < N; i++)
        trace += c[i][i] + grid[i][N - 1 - i];
    printf("trace=%ld c[2][3]=%d\n", trace, c[2][3]);
    int v[12] = {9, -3, 7, 0, 22, -15, 4, 4, 11, -1, 8, 3};
    bubble(v, 12);
    for (int i = 0; i < 12; i++)
        printf("%d ", v[i]);
    printf("\n");
    int *p = &v[3], *q = &v[10];
    printf("diff=%ld first=%d last=%d\n", (long)(q - p), *p, p[7]);
    return 0;
}
