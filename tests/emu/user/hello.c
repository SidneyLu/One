#include "rt.h"

int main(void) {
    putstr("hello from user mode\n");
    printf("%d %u %x %s %c\n", -42, 42u, 0xbeefu, "str", 'c');
    return 0;
}
