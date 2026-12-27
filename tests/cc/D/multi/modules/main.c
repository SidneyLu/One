/* Separate compilation with static variables of the same name in two files, constant tables
 * across files, and calls between C and assembly in both directions. */
#include "counter.h"
#include "rt.h"

static long triple(long v) {
    return v * 3;
}

int main(void) {
    int i;
    for (i = 0; i < counter_name_count; i++) {
        counter_add(i + 1);
        printf("%s ", counter_names[i]);
    }
    printf("\ncounter %d names %d\n", counter_get(), names_total());
    printf("asm %ld callback %ld\n", asm_mul_add(6, 7, -2), asm_call_back(triple, 14));
    return 0;
}
