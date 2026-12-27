/* Quicksort and binary search through pointers; sorting an array of strings. */
int putint(int v);
int putlong(long v);
int putstr(const char *s);
int putnl(void);
int putch(int c);

unsigned lcg_state = 2463534242U;

unsigned next_rand(void) {
    lcg_state = lcg_state * 1664525U + 1013904223U;
    return lcg_state >> 8;
}

void swap(int *a, int *b) {
    int t = *a;
    *a = *b;
    *b = t;
}

void quicksort(int *a, int lo, int hi) {
    while (lo < hi) {
        int pivot = a[lo + (hi - lo) / 2];
        int i = lo;
        int j = hi;
        while (i <= j) {
            while (a[i] < pivot)
                i++;
            while (a[j] > pivot)
                j--;
            if (i <= j) {
                swap(&a[i], &a[j]);
                i++;
                j--;
            }
        }
        if (j - lo < hi - i) {
            quicksort(a, lo, j);
            lo = i;
        } else {
            quicksort(a, i, hi);
            hi = j;
        }
    }
}

int bsearch_idx(const int *a, int n, int key) {
    int lo = 0;
    int hi = n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

int is_sorted(const int *a, int n) {
    const int *p;
    for (p = a + 1; p < a + n; p++)
        if (p[-1] > p[0])
            return 0;
    return 1;
}

int str_less(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a < (unsigned char)*b;
}

void sort_words(const char **w, int n) {
    int i;
    for (i = 1; i < n; i++) {
        const char *key = w[i];
        int j = i - 1;
        while (j >= 0 && str_less(key, w[j])) {
            w[j + 1] = w[j];
            j--;
        }
        w[j + 1] = key;
    }
}

int vals[1000];

int main(void) {
    int i;
    long sum = 0;
    int found = 0;
    const char *words[8];
    words[0] = "pear";
    words[1] = "apple";
    words[2] = "fig";
    words[3] = "banana";
    words[4] = "apricot";
    words[5] = "cherry";
    words[6] = "date";
    words[7] = "app";
    for (i = 0; i < 1000; i++)
        vals[i] = (int)(next_rand() % 10000U) - 5000;
    putint(is_sorted(vals, 1000));
    putch(32);
    quicksort(vals, 0, 999);
    putint(is_sorted(vals, 1000));
    putnl();
    for (i = 0; i < 1000; i++)
        sum += vals[i] * (long)(i % 7);
    putint(vals[0]);
    putch(32);
    putint(vals[500]);
    putch(32);
    putint(vals[999]);
    putch(32);
    putlong(sum);
    putnl();
    for (i = -5000; i < 5000; i += 37)
        if (bsearch_idx(vals, 1000, i) >= 0)
            found++;
    putint(found);
    putch(32);
    putint(bsearch_idx(vals, 1000, vals[123]) >= 0);
    putch(32);
    putint(bsearch_idx(vals, 1000, 6000));
    putnl();
    sort_words(words, 8);
    for (i = 0; i < 8; i++) {
        putstr(words[i]);
        putch(32);
    }
    putnl();
    return 0;
}
