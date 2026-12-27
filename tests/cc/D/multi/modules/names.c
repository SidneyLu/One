#include "counter.h"

static int total = 1000;

const char *const counter_names[] = {"alpha", "beta", "gamma"};
const int counter_name_count = sizeof counter_names / sizeof counter_names[0];

int names_total(void) {
    return total;
}
