#include "list.h"

int primes[] = {2, 3, 5, 7, 11, 13};

static int helper(void) {
    return 100;
}

int util_helper_value(void) {
    return helper();
}

int add(int a, int b) {
    return a + b;
}

int maxi(int a, int b) {
    return a > b ? a : b;
}
