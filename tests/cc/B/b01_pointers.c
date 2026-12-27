/* Pointers: address-of, dereference, pointer to pointer, arithmetic and comparison, void *,
 * pointers to arrays and array parameters. */
int putint(int v);
int putlong(long v);
int putnl(void);
int putch(int c);

void swap(int *a, int *b) {
    int t = *a;
    *a = *b;
    *b = t;
}

int sum(const int *p, int n) {
    int s = 0;
    const int *end = p + n;
    while (p < end)
        s += *p++;
    return s;
}

void fill(int **pp, int v) {
    **pp = v;
    (*pp)++;
}

int *max_of(int *a, int *b) {
    return *a >= *b ? a : b;
}

long distance(const int *a, const int *b) {
    return b - a;
}

int trace(int m[][4], int n) {
    int i;
    int t = 0;
    for (i = 0; i < n; i++)
        t += m[i][i];
    return t;
}

int row_sum(int (*row)[4]) {
    return (*row)[0] + (*row)[1] + (*row)[2] + (*row)[3];
}

int global_cell = 5;
int *global_ptr = &global_cell;
int arr[10];
int *arr_end = arr + 10;
int grid[4][4];

int main(void) {
    int x = 3;
    int y = 4;
    int *p = &x;
    int **pp = &p;
    int ***ppp = &pp;
    int i;
    int j;
    void *v;
    int *cursor = arr;
    swap(&x, &y);
    putint(x);
    putch(32);
    putint(y);
    putnl();
    *p = 10;
    **pp += 5;
    ***ppp *= 2;
    putint(x);
    putnl();
    for (i = 0; i < 10; i++)
        arr[i] = i * i;
    putint(sum(arr, 10));
    putch(32);
    putint(sum(arr + 3, 4));
    putch(32);
    putint(*(arr + 5));
    putch(32);
    putint(5 [arr]);
    putnl();
    fill(&cursor, 100);
    fill(&cursor, 200);
    putint(arr[0] + arr[1]);
    putch(32);
    putlong(distance(arr, cursor));
    putch(32);
    putlong(distance(arr_end, arr));
    putnl();
    putint(*max_of(&x, &y));
    putch(32);
    *max_of(&x, &y) = 0;
    putint(x + y);
    putnl();
    *global_ptr *= 3;
    putint(global_cell);
    putnl();
    putint(arr_end > cursor);
    putint(cursor == arr + 2);
    putint(cursor != &arr[2]);
    putint(&arr[9] >= arr_end - 1);
    putnl();
    v = arr;
    p = v;
    putint(p[9]);
    putch(32);
    p = (int *)v + 4;
    putint(p[-1]);
    putch(32);
    putint(*--p);
    putch(32);
    i = *p++;
    putint(i + *p);
    putnl();
    p = 0;
    putint(p == 0);
    putint(!p);
    p = &x;
    putint(p != 0);
    putint(!!p);
    putnl();
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            grid[i][j] = i * 10 + j;
    putint(trace(grid, 4));
    putch(32);
    putint(row_sum(&grid[2]));
    putch(32);
    putint(row_sum(grid + 3));
    putch(32);
    putint(*(*(grid + 1) + 2));
    putnl();
    return 0;
}
