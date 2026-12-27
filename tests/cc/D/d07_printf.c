/* Calling a variadic function in another translation unit (the runtime's printf) with many
 * arguments of mixed types; the formats used are the runtime's subset (rt.h). */
#include "rt.h"

int main(void) {
    long big = -1234567890123L;
    unsigned long ubig = 18446744073709551615UL;
    printf("[%d] [%5d] [%-5d] [%05d] [%-05d]\n", 42, 42, 42, 42, 42);
    printf("[%d] [%5d] [%05d] [%i]\n", -42, -42, -42, -2147483647 - 1);
    printf("[%x] [%X] [%8x] [%08X] [%lx]\n", 48879, 48879, 255, 255, 0xdeadbeefcafeUL);
    printf("[%ld] [%lu] [%zu] [%u]\n", big, ubig, sizeof(long), 4000000000U);
    printf("[%c%c%c] [%s] [%8s] [%-8s] [%%]\n", 'a', 'b', 'c', "str", "right", "left");
    printf("%d %d %d %d %d %d %d %d %d %d %d %d\n", 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12);
    printf("%s %ld %s %d %s %lu %c\n", "mixed", 1L << 40, "types", -1, "on the stack", 7UL, '!');
    return 0;
}
