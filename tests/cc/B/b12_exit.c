/* exit() from deep inside the call stack ends the program with its status; output is flushed. */
int putint(int v);
int putstr(const char *s);
int putnl(void);
void exit(int code);

int depth;

void dive(int n) {
    depth++;
    if (n == 0) {
        putstr("bottom reached at depth ");
        putint(depth);
        putnl();
        exit(7);
    }
    dive(n - 1);
    putstr("never printed");
    putnl();
}

int main(void) {
    putstr("start");
    putnl();
    dive(25);
    return 0;
}
