#include "rt.h"

static long values[100];
long cubes[8] = {0, 1, 8, 27, 64, 125, 216, 343};
static const char *words[] = {"linker", "sections", "work"};

int main(void) {
    long sum = 0;
    for (int i = 0; i < 100; i++)
        values[i] = i;
    for (int i = 0; i < 100; i++)
        sum += values[i];
    printf("sum=%ld\n", sum);
    const char *longest = words[0];
    for (int i = 1; i < 3; i++)
        if (strlen(words[i]) > strlen(longest))
            longest = words[i];
    printf("words=%d longest=%s\n", 3, longest);
    printf("table[3]=%ld\n", cubes[3]);
    return 0;
}
