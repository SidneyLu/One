/* Structures: nesting, self-reference, assignment, . and ->, arrays of structures, layout and padding. */
int putint(int v);
int putlong(long v);
int putnl(void);
int putch(int c);
void *malloc(unsigned long n);

struct point {
    int x;
    int y;
};

struct rect {
    struct point min, max;
};

struct node {
    int value;
    struct node *next;
};

struct mixed {
    char c;
    long l;
    short s;
};

struct tail {
    long l;
    char c;
};

int area(struct rect r) {
    return (r.max.x - r.min.x) * (r.max.y - r.min.y);
}

struct point add(struct point a, struct point b) {
    struct point r;
    r.x = a.x + b.x;
    r.y = a.y + b.y;
    return r;
}

void scale(struct rect *r, int k) {
    r->min.x *= k;
    r->min.y *= k;
    r->max.x *= k;
    r->max.y *= k;
}

struct node *push(struct node *head, int v) {
    struct node *n = malloc(sizeof *n);
    n->value = v;
    n->next = head;
    return n;
}

int length(const struct node *n) {
    int k = 0;
    for (; n; n = n->next)
        k++;
    return k;
}

struct node *reverse(struct node *n) {
    struct node *prev = 0;
    while (n) {
        struct node *next = n->next;
        n->next = prev;
        prev = n;
        n = next;
    }
    return prev;
}

void print_list(const struct node *n) {
    for (; n; n = n->next) {
        putint(n->value);
        putch(32);
    }
    putnl();
}

struct rect global_rect = {{-1, -2}, {3, 4}};
struct point pts[5];

int main(void) {
    struct rect r = {{1, 2}, {11, 22}};
    struct rect copy;
    struct point p;
    struct node *list = 0;
    struct point *pp;
    int i;
    copy = r;
    copy.max.x = 5;
    putint(area(r));
    putch(32);
    putint(area(copy));
    putch(32);
    putint(area(global_rect));
    putnl();
    p = add(r.min, r.max);
    putint(p.x);
    putch(32);
    putint(p.y);
    putnl();
    scale(&copy, 3);
    putint(copy.min.x + copy.min.y + copy.max.x + copy.max.y);
    putch(32);
    putint(r.max.x);
    putnl();
    for (i = 1; i <= 10; i++)
        list = push(list, i * i);
    putint(length(list));
    putnl();
    print_list(list);
    list = reverse(list);
    print_list(list);
    list->next->next->value = -1;
    print_list(list->next);
    for (i = 0; i < 5; i++) {
        pts[i].x = i;
        pts[i].y = i * 10;
    }
    for (pp = pts; pp < pts + 5; pp++)
        pp->x += pp->y;
    putint(pts[4].x);
    putch(32);
    putint((int)(&pts[3] - &pts[0]));
    putch(32);
    putint((int)((char *)&pts[3] - (char *)&pts[0]));
    putnl();
    putint((int)sizeof(struct point));
    putch(32);
    putint((int)sizeof(struct rect));
    putch(32);
    putint((int)sizeof(struct node));
    putch(32);
    putint((int)sizeof(struct mixed));
    putch(32);
    putint((int)sizeof(struct tail));
    putch(32);
    putint((int)sizeof pts);
    putnl();
    {
        struct mixed m;
        putint((int)((char *)&m.l - (char *)&m));
        putch(32);
        putint((int)((char *)&m.s - (char *)&m));
        putnl();
    }
    {
        struct rect a = r;
        struct rect *pa = &a;
        struct rect b;
        b = *pa;
        pa->min = pa->max;
        putint(b.min.x);
        putch(32);
        putint(a.min.x);
        putnl();
    }
    return 0;
}
