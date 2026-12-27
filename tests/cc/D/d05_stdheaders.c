/* The freestanding headers one-cc ships: stddef.h stdint.h stdbool.h limits.h stdarg.h. */
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rt.h"

struct s {
    char c;
    int i;
    long l;
};

int vsum(int n, ...) {
    va_list ap;
    int t = 0;
    va_start(ap, n);
    while (n--)
        t += va_arg(ap, int);
    va_end(ap);
    return t;
}

int main(void) {
    int arr[10];
    size_t n = sizeof(struct s);
    ptrdiff_t d = &arr[7] - &arr[2];
    int8_t i8 = INT8_MIN;
    uint8_t u8 = UINT8_MAX;
    int16_t i16 = INT16_MAX;
    uint16_t u16 = UINT16_MAX;
    int32_t i32 = INT32_MIN;
    uint32_t u32 = UINT32_MAX;
    int64_t i64 = INT64_MIN;
    uint64_t u64 = UINT64_MAX;
    intptr_t ip = (intptr_t)&n;
    uintptr_t up = (uintptr_t)&n;
    bool flag = true;
    printf("%zu %zu %zu %ld\n", n, offsetof(struct s, i), offsetof(struct s, l), (long)d);
    printf("%d %d %d %d\n", i8, u8, i16, u16);
    printf("%d %u %ld %lu\n", i32, u32, i64, u64);
    printf("%d %d %d %d %d\n", CHAR_BIT, CHAR_MAX, CHAR_MIN, SCHAR_MIN, UCHAR_MAX);
    printf("%d %d %d %u\n", SHRT_MIN, INT_MAX, INT_MIN, UINT_MAX);
    printf("%ld %ld %lu\n", LONG_MAX, LONG_MIN, ULONG_MAX);
    printf("%lu %d\n", (unsigned long)SIZE_MAX, (uintptr_t)ip == up);
    printf("%d %d %d\n", NULL == (void *)0, flag, true + true);
    printf("%lu %ld %d\n", UINT64_C(1) << 63, INT64_C(-5), (int)sizeof(INT32_C(1)));
    printf("%d %d %d\n", vsum(4, 1, 2, 3, 4), (int)sizeof(size_t), (int)sizeof(ptrdiff_t));
    return 0;
}
