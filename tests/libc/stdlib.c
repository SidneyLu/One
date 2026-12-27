#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static int cmp_str(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

int main(void) {
    int counts[6] = {0};
    for (int c = 0; c < 128; c++) {
        counts[0] += !!isalpha(c);
        counts[1] += !!isdigit(c);
        counts[2] += !!isspace(c);
        counts[3] += !!ispunct(c);
        counts[4] += !!isxdigit(c);
        counts[5] += !!isprint(c);
    }
    printf("ctype alpha=%d digit=%d space=%d punct=%d xdigit=%d print=%d\n", counts[0], counts[1], counts[2], counts[3],
           counts[4], counts[5]);
    printf("toupper=%c tolower=%c isupper=%d islower=%d iscntrl=%d isalnum=%d\n", toupper('q'), tolower('Q'),
           !!isupper('A'), !!islower('A'), !!iscntrl('\n'), !!isalnum('_'));
    printf("atoi=%d %d atol=%ld\n", atoi("  -1234xyz"), atoi("+42"), atol("9876543210"));
    char *end;
    printf("strtol=%ld rest=[%s]\n", strtol("0x1fZ", &end, 16), end);
    printf("strtol base0=%ld %ld %ld\n", strtol("0x10", NULL, 0), strtol("010", NULL, 0), strtol("10", NULL, 0));
    printf("strtol base2=%ld base36=%ld\n", strtol("-1011", NULL, 2), strtol("zz", NULL, 36));
    errno = 0;
    long big = strtol("99999999999999999999", NULL, 10);
    printf("strtol overflow=%d errno=%d\n", big == LONG_MAX, errno == ERANGE);
    printf("strtoul=%lu strtoll=%lld strtoull=%llu\n", strtoul("4294967296", NULL, 10), strtoll("-9223372036854775807", NULL, 10),
           strtoull("18446744073709551615", NULL, 10));
    printf("abs=%d labs=%ld\n", abs(-17), labs(-123456789012L));
    int nums[] = {42, -7, 19, 0, 1000, -300, 5, 5};
    qsort(nums, 8, sizeof nums[0], cmp_int);
    printf("qsort:");
    for (int i = 0; i < 8; i++)
        printf(" %d", nums[i]);
    printf("\n");
    const char *names[] = {"pear", "apple", "fig", "banana", "cherry"};
    qsort(names, 5, sizeof names[0], cmp_str);
    printf("qsort strings: %s %s %s %s %s\n", names[0], names[1], names[2], names[3], names[4]);
    int key = 19, *found = bsearch(&key, nums, 8, sizeof nums[0], cmp_int);
    int missing = 6;
    printf("bsearch=%ld missing=%d\n", found ? (long)(found - nums) : -1L, bsearch(&missing, nums, 8, sizeof nums[0], cmp_int) == NULL);
    srand(7);
    int a = rand(), b = rand();
    srand(7);
    printf("rand repeatable=%d nonneg=%d\n", a == rand() && b == rand(), a >= 0 && a <= RAND_MAX);
    setenv("ONE_TEST_VAR", "first", 1);
    setenv("ONE_TEST_VAR", "second", 0);
    printf("getenv=%s\n", getenv("ONE_TEST_VAR"));
    unsetenv("ONE_TEST_VAR");
    printf("unset=%d\n", getenv("ONE_TEST_VAR") == NULL);
    return 0;
}
