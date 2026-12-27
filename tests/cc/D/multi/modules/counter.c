#include "counter.h"

/* names.c has a static variable with the same name */
static int total;

void counter_add(int n) {
    total += n;
}

int counter_get(void) {
    return total;
}
