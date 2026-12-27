/* Separate compilation: functions, globals and an array defined in other files, static functions
 * with the same name in two files, function pointers across files. */
#include "list.h"
#include "rt.h"

int util_helper_value(void);
int add(int a, int b);
int maxi(int a, int b);

int main(void) {
    struct item *l = 0;
    int i;
    printf("%s empty=%d\n", list_name, list_is_empty(l));
    for (i = 0; i < 6; i++)
        l = list_push(l, primes[i] * (i + 1));
    list_print(l);
    printf("count %d sum %d max %d\n", list_count(l), list_reduce(l, add, 0), list_reduce(l, maxi, 0));
    printf("allocations %d helper %d empty=%d\n", list_allocations, util_helper_value(), list_is_empty(l));
    return list_count(l);
}
