// The auxiliary vector (docs/spec/abi.md §5).
#include "rt.h"

extern char _start[];

int main(int argc, char **argv, char **envp) {
    char **p = envp;
    while (*p)
        p++;
    unsigned long *aux = (unsigned long *)(p + 1);
    unsigned long pagesz = 0, entry = 0, phent = 0, phnum = 0, hwcap = 0, hwcap2 = 0, random = 0, clktck = 0;
    for (; aux[0]; aux += 2) {
        switch (aux[0]) {
        case 6: pagesz = aux[1]; break;
        case 9: entry = aux[1]; break;
        case 4: phent = aux[1]; break;
        case 5: phnum = aux[1]; break;
        case 16: hwcap = aux[1]; break;
        case 26: hwcap2 = aux[1]; break;
        case 25: random = aux[1]; break;
        case 17: clktck = aux[1]; break;
        }
    }
    printf("AT_PAGESZ=%lu\n", pagesz);
    printf("AT_ENTRY is _start: %s\n", entry == (unsigned long)_start ? "yes" : "no");
    printf("AT_PHENT=%lu AT_PHNUM>0: %s\n", phent, phnum > 0 ? "yes" : "no");
    printf("AT_RANDOM present: %s\n", random ? "yes" : "no");
    printf("AT_CLKTCK=%lu\n", clktck);
    printf("HWCAP fp=%lu asimd=%lu atomics=%lu sve=%lu\n", hwcap & 1, (hwcap >> 1) & 1, (hwcap >> 8) & 1, (hwcap >> 22) & 1);
    printf("HWCAP2 sve2=%lu\n", (hwcap2 >> 1) & 1);
    printf("sp aligned: %s\n", ((unsigned long)rt_initial_sp & 15) == 0 ? "yes" : "no");
    return 0;
}
