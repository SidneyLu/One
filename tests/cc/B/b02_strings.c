/* String and character literals, escapes, char arrays, string functions written with pointers. */
int putstr(const char *s);
int putint(int v);
int putch(int c);
int putnl(void);

unsigned long my_strlen(const char *s) {
    const char *p = s;
    while (*p)
        p++;
    return p - s;
}

char *my_strcpy(char *d, const char *s) {
    char *r = d;
    while ((*d++ = *s++))
        ;
    return r;
}

char *my_strcat(char *d, const char *s) {
    my_strcpy(d + my_strlen(d), s);
    return d;
}

int my_strcmp(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

void reverse(char *s) {
    char *e = s + my_strlen(s) - 1;
    while (s < e) {
        char t = *s;
        *s++ = *e;
        *e-- = t;
    }
}

int count_char(const char *s, char c) {
    int n = 0;
    for (; *s; s++)
        if (*s == c)
            n++;
    return n;
}

void to_upper(char *s) {
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z')
            *s = *s - 'a' + 'A';
}

void format_long(long v, char *buf) {
    char tmp[24];
    int n = 0;
    unsigned long u = v < 0 ? 0ul - (unsigned long)v : (unsigned long)v;
    do {
        tmp[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u);
    if (v < 0)
        *buf++ = '-';
    while (n)
        *buf++ = tmp[--n];
    *buf = '\0';
}

int main(void) {
    char buf[64];
    char num[24];
    const char *msg = "Hello, OneC!";
    char local[] = "stack string";
    char sized[20] = "abc";
    char c;
    putstr(msg);
    putnl();
    putint((int)my_strlen(msg));
    putnl();
    putstr("tab:\tquote:\" apostrophe:\' backslash:\\ hex:\x41\x42 octal:\101\102\60 q?\n");
    putint('A');
    putch(32);
    putint('\n');
    putch(32);
    putint('\0');
    putch(32);
    putint('\x7f');
    putch(32);
    putint('\377');
    putch(32);
    putint('\'');
    putch(32);
    putint('"');
    putch(32);
    putint('\r');
    putch(32);
    putint('\t');
    putnl();
    my_strcpy(buf, msg);
    reverse(buf);
    putstr(buf);
    putnl();
    my_strcpy(buf, "con");
    my_strcat(buf, "cat");
    my_strcat(buf, "enate");
    putstr(buf);
    putnl();
    putint(my_strcmp("apple", "apricot") < 0);
    putint(my_strcmp("same", "same"));
    putint(my_strcmp("b", "a") > 0);
    putint(my_strcmp("", "x") < 0);
    putnl();
    putint(count_char("mississippi", 's'));
    putnl();
    putstr(local);
    putch(32);
    putint((int)sizeof local);
    putch(32);
    putint((int)sizeof sized);
    putch(32);
    putint(sized[3]);
    putch(32);
    putint(sized[19]);
    putnl();
    local[0] = 'S';
    to_upper(local + 6);
    putstr(local);
    putnl();
    putch("0123456789abcdef"[11]);
    putch(*"xyz");
    putch(*("xyz" + 2));
    putnl();
    putint((int)sizeof "abc");
    putch(32);
    putint((int)sizeof(char *));
    putnl();
    putstr("adjacent " "literals "
           "concatenate");
    putnl();
    for (c = 'a'; c <= 'z'; c += 5)
        putch(c);
    putnl();
    c = (char)200;
    putint(c > 0);
    putch(32);
    putint(c);
    putnl();
    format_long(-9876543210L, num);
    putstr(num);
    putch(32);
    format_long(0, num);
    putstr(num);
    putnl();
    return 0;
}
