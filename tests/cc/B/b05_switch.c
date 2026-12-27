/* switch: dense (jump table) and sparse cases, fallthrough, default anywhere, nesting, Duff's device. */
int putint(int v);
int putstr(const char *s);
int putnl(void);
int putch(int c);

const char *name(int d) {
    switch (d) {
    case 0:
        return "zero";
    case 1:
        return "one";
    case 2:
        return "two";
    case 3:
        return "three";
    default:
        return "many";
    }
}

int fallthrough(int n) {
    int r = 0;
    switch (n) {
    case 3:
        r += 100;
    case 2:
        r += 10;
    case 1:
        r += 1;
        break;
    case 0:
        r = -1;
        break;
    default:
        r = 999;
    }
    return r;
}

int sparse(long v) {
    switch (v) {
    case -1000000:
        return 1;
    case 7:
        return 2;
    case 123456789012L:
        return 3;
    case 0x7fffffff:
        return 4;
    case -1:
        return 5;
    default:
        return 0;
    }
}

int dense(unsigned v) {
    switch (v) {
    case 10: return 3;
    case 11: return 1;
    case 12: return 4;
    case 13: return 1;
    case 14: return 5;
    case 15: return 9;
    case 16: return 2;
    case 17: return 6;
    case 18: return 5;
    case 19: return 3;
    case 20: return 5;
    case 21: return 8;
    }
    return -1;
}

int vowels(const char *s) {
    int n = 0;
    for (; *s; s++)
        switch (*s) {
        case 'a':
        case 'e':
        case 'i':
        case 'o':
        case 'u':
            n++;
            break;
        default:
            break;
        }
    return n;
}

int nested(int a, int b) {
    switch (a) {
    case 1:
        switch (b) {
        case 1:
            return 11;
        case 2:
            return 12;
        }
        return 10;
    case 2:
        return 20;
    }
    return 0;
}

int default_middle(int x) {
    int r = 0;
    switch (x) {
    case 1:
        r = 1;
        break;
    default:
        r = 50;
    case 2:
        r += 2;
        break;
    case 3:
        r = 3;
    }
    return r;
}

int loop_switch(int n) {
    int i;
    int acc = 0;
    for (i = 0; i < n; i++) {
        switch (i % 4) {
        case 0:
            continue;
        case 1:
            acc += i;
            break;
        case 2:
            acc -= 1;
            break;
        default:
            if (acc > 20)
                return acc;
        }
        acc *= 2;
    }
    return acc;
}

void duff_copy(char *to, const char *from, int count) {
    int n = (count + 7) / 8;
    switch (count % 8) {
    case 0:
        do {
            *to++ = *from++;
    case 7:
            *to++ = *from++;
    case 6:
            *to++ = *from++;
    case 5:
            *to++ = *from++;
    case 4:
            *to++ = *from++;
    case 3:
            *to++ = *from++;
    case 2:
            *to++ = *from++;
    case 1:
            *to++ = *from++;
        } while (--n > 0);
    }
}

int main(void) {
    int i;
    char buf[32];
    for (i = -1; i < 5; i++) {
        putstr(name(i));
        putch(32);
    }
    putnl();
    for (i = -1; i < 5; i++) {
        putint(fallthrough(i));
        putch(32);
    }
    putnl();
    putint(sparse(-1000000));
    putint(sparse(7));
    putint(sparse(123456789012L));
    putint(sparse(0x7fffffff));
    putint(sparse(-1));
    putint(sparse(8));
    putnl();
    for (i = 8; i < 24; i++)
        putint(dense(i) + 1);
    putnl();
    putint(vowels("the quick brown fox jumps over the lazy dog"));
    putnl();
    putint(nested(1, 1));
    putch(32);
    putint(nested(1, 2));
    putch(32);
    putint(nested(1, 3));
    putch(32);
    putint(nested(2, 0));
    putch(32);
    putint(nested(5, 5));
    putnl();
    for (i = 0; i < 5; i++) {
        putint(default_middle(i));
        putch(32);
    }
    putnl();
    putint(loop_switch(10));
    putch(32);
    putint(loop_switch(30));
    putnl();
    for (i = 1; i <= 17; i += 4) {
        int k;
        for (k = 0; k < 32; k++)
            buf[k] = '.';
        buf[31] = 0;
        duff_copy(buf, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", i);
        putstr(buf);
        putnl();
    }
    return 0;
}
