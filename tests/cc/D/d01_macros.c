/* Object-like and function-like macros, # and ##, variadic macros, rescanning, #undef. */
#include "rt.h"

#define SQUARE(x) ((x) * (x))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define STR(x) #x
#define XSTR(x) STR(x)
#define CAT(a, b) a##b
#define XCAT(a, b) CAT(a, b)
#define VERSION 3
#define TRACE(fmt, ...) printf("[%s] " fmt "\n", __func__, __VA_ARGS__)
#define LOG(...) printf(__VA_ARGS__)
#define COUNT_ARGS(...) COUNT_ARGS_(__VA_ARGS__, 5, 4, 3, 2, 1)
#define COUNT_ARGS_(a, b, c, d, e, n, ...) n
#define F(x) x + 1
#define G F
#define NESTED(x) SQUARE(MAX(x, 2))
#define SWAP(t, a, b)                                                                              \
    do {                                                                                           \
        t tmp_ = (a);                                                                              \
        (a) = (b);                                                                                 \
        (b) = tmp_;                                                                                \
    } while (0)
#define HERE __LINE__
#define twice(x) (2 * (x))
#define EMPTY
#define PAREN_ARG(x) x
#define OBJ_LIKE (1 + 2)
#define FUNC_LIKE() 42
#define FIELD(name) int field_##name;
#define MAKE_GETTER(name)                                                                          \
    int get_##name(void) { return name##_value; }

struct fields {
    FIELD(a)
    FIELD(b)
};

int depth_value = 12;
MAKE_GETTER(depth)

int self_value = 4;
/* a macro is not expanded again inside its own expansion */
#define self_value self_value + 1

int main(void) {
    int var1 = 10;
    int twice = 5;
    int a = 1;
    int b = 2;
    struct fields fs;
    printf("%d %d\n", SQUARE(3 + 1), MAX(7, SQUARE(2)));
    printf("%s|%s|%s\n", STR(hello   world), XSTR(VERSION), STR(VERSION));
    printf("%s\n", STR(a "b\n" 'c'));
    CAT(var, 1)++;
    printf("%d %d\n", var1, XCAT(0x, 1F));
    TRACE("%d+%d", 1, 2);
    LOG("plain\n");
    printf("%d %d %d\n", COUNT_ARGS(x), COUNT_ARGS(x, y, z), COUNT_ARGS(1, 2, 3, 4, 5));
    printf("%d\n", G(2) * 3);
    printf("%d\n", NESTED(5) + NESTED(1));
    SWAP(int, a, b);
    printf("%d %d\n", a, b);
    printf("%d\n", HERE);
    printf("%d %d\n", twice, twice(twice));
    printf("%d\n", self_value);
    printf("%d %d\n", OBJ_LIKE * 2, FUNC_LIKE());
    printf("%d\n", PAREN_ARG(EMPTY 7 EMPTY));
    fs.field_a = 3;
    fs.field_b = 4;
    printf("%d %d\n", fs.field_a * fs.field_b, get_depth());
#undef SQUARE
#define SQUARE(x) 0
    printf("%d\n", SQUARE(9));
    return 0;
}
