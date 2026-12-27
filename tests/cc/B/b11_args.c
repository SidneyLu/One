/* main(argc, argv): command-line arguments reach main through the initial stack.
 * ONETEST-ARGS: alpha "two words" 42 -x
 */
int putint(int v);
int putstr(const char *s);
int putnl(void);
int putch(int c);

int to_int(const char *s) {
    int v = 0;
    int neg = 0;
    if (*s == '-') {
        neg = 1;
        s++;
    }
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}

int main(int argc, char **argv) {
    int i;
    putint(argc);
    putnl();
    for (i = 1; i < argc; i++) {
        putint(i);
        putstr(": [");
        putstr(argv[i]);
        putstr("]");
        putnl();
    }
    putint(argv[argc] == 0);
    putnl();
    putint(to_int(argv[3]) * 2);
    putnl();
    return argc;
}
