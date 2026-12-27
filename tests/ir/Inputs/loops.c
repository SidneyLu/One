int printf(const char *fmt, ...);

static int data[256];

int main(void) {
    int n = 256, scale = 3;
    for (int i = 0; i < n; i++)
        data[i] = (i * 37) % 101;
    long sum = 0, invariant_hits = 0;
    for (int i = 0; i < n; i++) {
        int k = scale * 4 + 1;          /* loop invariant */
        sum += data[i] * k + data[i] * k;
        if (data[i] > 50)
            invariant_hits += scale * 2;
    }
    int histogram[8] = {0};
    for (int i = 0; i < n; i++)
        histogram[data[i] / 13]++;
    printf("sum=%ld hits=%ld\n", sum, invariant_hits);
    for (int i = 0; i < 8; i++)
        printf("%d ", histogram[i]);
    printf("\n");
    unsigned h = 2166136261u;
    for (int i = 0; i < n; i++)
        h = (h ^ (unsigned)data[i]) * 16777619u;
    printf("hash=%x\n", h);
    return 0;
}
