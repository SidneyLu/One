/* A binary search tree: insertion, lookup, deletion, traversal with a callback, height. */
int putint(int v);
int putlong(long v);
int putnl(void);
int putch(int c);
void *malloc(unsigned long n);

typedef struct tree {
    int key;
    int count;
    struct tree *left, *right;
} tree;

tree *insert(tree *t, int key) {
    if (!t) {
        t = malloc(sizeof *t);
        t->key = key;
        t->count = 1;
        t->left = t->right = 0;
        return t;
    }
    if (key < t->key)
        t->left = insert(t->left, key);
    else if (key > t->key)
        t->right = insert(t->right, key);
    else
        t->count++;
    return t;
}

const tree *find(const tree *t, int key) {
    while (t && t->key != key)
        t = key < t->key ? t->left : t->right;
    return t;
}

tree *remove_key(tree *t, int key) {
    if (!t)
        return 0;
    if (key < t->key) {
        t->left = remove_key(t->left, key);
    } else if (key > t->key) {
        t->right = remove_key(t->right, key);
    } else if (!t->left) {
        return t->right;
    } else if (!t->right) {
        return t->left;
    } else {
        tree *m = t->right;
        while (m->left)
            m = m->left;
        t->key = m->key;
        t->count = m->count;
        t->right = remove_key(t->right, m->key);
    }
    return t;
}

int height(const tree *t) {
    int l;
    int r;
    if (!t)
        return 0;
    l = height(t->left);
    r = height(t->right);
    return 1 + (l > r ? l : r);
}

struct stats {
    long sum;
    int nodes;
    int last;
    int ordered;
};

void walk(const tree *t, void (*visit)(const tree *, struct stats *), struct stats *st) {
    if (!t)
        return;
    walk(t->left, visit, st);
    visit(t, st);
    walk(t->right, visit, st);
}

void accumulate(const tree *t, struct stats *st) {
    st->sum += (long)t->key * t->count;
    st->nodes++;
    if (st->nodes > 1 && t->key <= st->last)
        st->ordered = 0;
    st->last = t->key;
}

void print_first(const tree *t, struct stats *st) {
    if (st->nodes < 12) {
        putint(t->key);
        putch(32);
    }
    st->nodes++;
}

int main(void) {
    tree *root = 0;
    unsigned seed = 7;
    int i;
    struct stats st = {0, 0, 0, 1};
    for (i = 0; i < 200; i++) {
        seed = seed * 1103515245U + 12345U;
        root = insert(root, (int)((seed >> 16) % 500U));
    }
    walk(root, accumulate, &st);
    putint(st.nodes);
    putch(32);
    putlong(st.sum);
    putch(32);
    putint(st.ordered);
    putch(32);
    putint(height(root));
    putnl();
    for (i = 0; i < 500; i += 50) {
        const tree *f = find(root, i);
        putint(f ? f->count : 0);
    }
    putnl();
    for (i = 0; i < 500; i += 3)
        root = remove_key(root, i);
    st.sum = 0;
    st.nodes = 0;
    st.ordered = 1;
    walk(root, accumulate, &st);
    putint(st.nodes);
    putch(32);
    putlong(st.sum);
    putch(32);
    putint(st.ordered);
    putch(32);
    putint(height(root));
    putnl();
    st.nodes = 0;
    walk(root, print_first, &st);
    putnl();
    return 0;
}
