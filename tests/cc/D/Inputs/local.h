/* Included as "Inputs/local.h" by d04_include.c; its own quoted include is found next to it. */
#include "nested.h"

#define LOCAL_VALUE (NESTED_VALUE * 10 + 1)

static int local_helper(int x) {
    return x + LOCAL_VALUE;
}
