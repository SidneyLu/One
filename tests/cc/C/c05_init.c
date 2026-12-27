/* Initializers: nested braces, brace elision, designators, strings for char arrays,
 * address constants, compound literals, zero filling. */
int putint(int v);
int putlong(long v);
int putstr(const char *s);
int putnl(void);
int putch(int c);

struct pt {
    int x, y;
};

struct cfg {
    const char *name;
    int flags;
    struct pt origin;
    int vals[4];
};

struct named {
    char tag[6];
    int n;
};

struct cfg global_cfg = {.name = "global", .origin = {.y = 9}, .vals = {[2] = 7, [0] = 1}};
int sparse[10] = {[3] = 30, [7] = 70, 80};
char greeting[] = "hi there";
char exact[3] = "abc";
char padded[8] = "ab";
const char *names[] = {"zero", "one", "two"};
int *ptr_to_elem = &sparse[7];
struct pt pts[] = {{1, 2}, [3] = {7, 8}, {9}};
int matrix[3][3] = {[1] = {[1] = 5}, [2][2] = 9};
static long counts[4] = {1};
const char *const *name_ref = &names[1];
struct named nm = {"abc", 5};
char *greeting_tail = greeting + 3;
long sizes[] = {sizeof(struct cfg), sizeof greeting, sizeof pts / sizeof pts[0]};

int area(struct pt p) {
    return p.x * p.y;
}

int sum(const int *a, int n) {
    int s = 0;
    int i;
    for (i = 0; i < n; i++)
        s += a[i];
    return s;
}

void show_cfg(const struct cfg *c) {
    int i;
    putstr(c->name);
    putch(32);
    putint(c->flags);
    putch(32);
    putint(c->origin.x);
    putch(',');
    putint(c->origin.y);
    for (i = 0; i < 4; i++) {
        putch(32);
        putint(c->vals[i]);
    }
    putnl();
}

int main(void) {
    int i;
    struct cfg local = {.flags = 3, .name = "local"};
    struct cfg elided = {"elided", 1, 2, 3, 4, 5, 6, 7};
    struct pt *p = &(struct pt){3, 4};
    int *arr = (int[]){5, 6, 7};
    int auto_arr[5] = {1, 2};
    char buf[10] = {'a', 'b'};
    show_cfg(&global_cfg);
    show_cfg(&local);
    show_cfg(&elided);
    for (i = 0; i < 10; i++) {
        putint(sparse[i]);
        putch(32);
    }
    putnl();
    putstr(greeting);
    putch(32);
    putint((int)sizeof greeting);
    putch(32);
    putint(exact[0] + exact[2]);
    putch(32);
    putint((int)sizeof exact);
    putch(32);
    putint(padded[2] + padded[7]);
    putnl();
    putstr(names[2]);
    putch(32);
    putstr(*name_ref);
    putch(32);
    putint(*ptr_to_elem);
    putch(32);
    putstr(greeting_tail);
    putnl();
    putint((int)(sizeof pts / sizeof pts[0]));
    for (i = 0; i < 5; i++) {
        putch(32);
        putint(pts[i].x);
        putch(',');
        putint(pts[i].y);
    }
    putnl();
    for (i = 0; i < 9; i++)
        putint(matrix[i / 3][i % 3]);
    putch(32);
    putlong(counts[0] + counts[3]);
    putnl();
    putint(p->x * p->y);
    putch(32);
    putint(sum(arr, 3));
    putch(32);
    putint(area((struct pt){6, 7}));
    putch(32);
    putint(sum((int[4]){1, 1, 1}, 4));
    putnl();
    putint(sum(auto_arr, 5));
    putch(32);
    putint(buf[0] + buf[1] + buf[9]);
    putch(32);
    putstr(nm.tag);
    putch(32);
    putint(nm.n);
    putnl();
    putlong(sizes[0]);
    putch(32);
    putlong(sizes[1]);
    putch(32);
    putlong(sizes[2]);
    putnl();
    return 0;
}
