/* Recursive calls, for the return-address stack. */
#include "rt.h"

static int fib(int n) {
    if (n < 2)
        return n;
    return fib(n - 1) + fib(n - 2);
}

static int nest(int n) {
    if (n == 0)
        return 1;
    return nest(n - 1) + 1;
}

int main(void) {
    putint(fib(20));
    putch(' ');
    putint(nest(100));
    putnl();
    return 0;
}
