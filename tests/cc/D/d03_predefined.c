/* Predefined macros (onec.md section 1, stage D); tests compile with -ffreestanding at the int level. */
#include "rt.h"

int ends_with(const char *s, const char *suffix) {
    unsigned long n = strlen(s);
    unsigned long m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

int main(void) {
    printf("line %d\n", __LINE__);
    printf("file %d\n", ends_with(__FILE__, "d03_predefined.c"));
    printf("stdc %d c11 %d hosted %d\n", __STDC__, __STDC_VERSION__ >= 201112L, __STDC_HOSTED__);
    printf("aarch64 %d el %d lp64 %d\n", __aarch64__, __AARCH64EL__, __LP64__);
    printf("sizeof pointer %d long %d int %d\n", __SIZEOF_POINTER__, __SIZEOF_LONG__, __SIZEOF_INT__);
#ifdef __CHAR_UNSIGNED__
    printf("char is unsigned\n");
#endif
#ifdef __ARM_FP
    printf("fp\n");
#else
    printf("no fp at the int level\n");
#endif
#if defined(__ARM_NEON) || defined(__ARM_FEATURE_SVE)
    printf("simd\n");
#else
    printf("no simd at the int level\n");
#endif
    printf("func %s\n", __func__);
    return 0;
}
