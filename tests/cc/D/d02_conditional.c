/* Conditional inclusion: #if/#elif/#else/#endif, defined, #ifdef/#ifndef, #undef,
 * integer constant expressions (evaluated in intmax_t/uintmax_t). */
#include "rt.h"

#define LEVEL 3
#define FEATURE_A
#define EXPR (LEVEL * 2 + 1)

#if LEVEL > 2 && defined(FEATURE_A)
#define MODE "a3"
#elif LEVEL > 1
#define MODE "x2"
#else
#define MODE "x"
#endif

#ifndef FEATURE_B
#define B_VALUE 0
#else
#error "FEATURE_B must not be defined"
#endif

#if 0
This group is skipped, so it only has to consist of preprocessing tokens
int int int ; #not_a_directive_here
#error "skipped groups do not run #error"
#endif

#if (1 << 4) == 16 && -1 < 0 && 10 / 3 == 3 && 10 % 3 == 1 && (2 ? 5 : 6) == 5 && !defined(NOPE)
#define ARITH_OK 1
#else
#define ARITH_OK 0
#endif

#if defined NOPE || UNDEFINED_IDENTIFIER
#error "undefined identifiers in #if evaluate to 0"
#endif

#ifdef LEVEL
#if LEVEL == 3
#define NESTED_OK 1
#elif LEVEL == 4
#error "wrong branch"
#endif
#else
#error "LEVEL must be defined"
#endif

#if -1 > 0u
#define UNSIGNED_PROMO 1
#else
#define UNSIGNED_PROMO 0
#endif

#if 'A' == 65 && '\n' == 10
#define CHARS_OK 1
#else
#define CHARS_OK 0
#endif

#if EXPR == 7
#define EXPR_OK 1
#else
#define EXPR_OK 0
#endif

#if 0x7fffffffffffffff > 0 && 18446744073709551615u == -1
#define WIDE_OK 1
#else
#define WIDE_OK 0
#endif

#define VALUE_A 10
#if VALUE_A > 5
#  undef VALUE_A
#  define VALUE_A 20
#endif

#if defined(__aarch64__) && __LP64__ == 1
#define ARCH "aarch64-lp64"
#else
#define ARCH "other"
#endif

#ifdef FEATURE_A
#undef FEATURE_A
#endif
#ifdef FEATURE_A
#error "FEATURE_A was undefined"
#endif

int main(void) {
    printf("mode=%s b=%d arith=%d nested=%d\n", MODE, B_VALUE, ARITH_OK, NESTED_OK);
    printf("unsigned=%d chars=%d expr=%d wide=%d\n", UNSIGNED_PROMO, CHARS_OK, EXPR_OK, WIDE_OK);
    printf("a=%d arch=%s\n", VALUE_A, ARCH);
#if LEVEL >= 3
    printf("level>=3\n");
#endif
#if LEVEL < 3
    printf("level<3\n");
#elif LEVEL == 3
    printf("level==3\n");
#else
    printf("level>3\n");
#endif
    return 0;
}
