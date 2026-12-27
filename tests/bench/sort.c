/* Integer sort. Another IPC sample; the checksum is the sorted contents, not the timing. */
#include "rt.h"

static void sort(int *a, int n) {
    int i, j;
    for (i = 1; i < n; i++) {
        int v = a[i];
        j = i;
        while (j > 0 && a[j - 1] > v) {
            a[j] = a[j - 1];
            j--;
        }
        a[j] = v;
    }
}

int main(void) {
    int a[64];
    int i, sum = 0;
    for (i = 0; i < 64; i++)
        a[i] = (i * 37 + 11) % 64;
    sort(a, 64);
    for (i = 0; i < 64; i++)
        sum = sum * 3 + a[i];
    putint(sum);
    putnl();
    return 0;
}
