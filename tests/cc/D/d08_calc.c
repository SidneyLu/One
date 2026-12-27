/* An expression evaluator: hand-written scanner, precedence-climbing parser, variables,
 * assignment and error reporting. */
#include <stdbool.h>

#include "rt.h"

#define MAX_VARS 26
#define IS_DIGIT(c) ((c) >= '0' && (c) <= '9')
#define IS_ALPHA(c) ((c) >= 'a' && (c) <= 'z')
#define IS_SPACE(c) ((c) == ' ' || (c) == '\t')
#define COUNT_OF(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct {
    const char *p;
    long vars[MAX_VARS];
    bool error;
    const char *message;
} parser;

static long expr(parser *ps);

static void skip(parser *ps) {
    while (IS_SPACE(*ps->p))
        ps->p++;
}

static void fail(parser *ps, const char *msg) {
    if (!ps->error) {
        ps->error = true;
        ps->message = msg;
    }
}

static long primary(parser *ps) {
    skip(ps);
    if (IS_DIGIT(*ps->p)) {
        long v = 0;
        while (IS_DIGIT(*ps->p))
            v = v * 10 + (*ps->p++ - '0');
        return v;
    }
    if (IS_ALPHA(*ps->p)) {
        int idx = *ps->p++ - 'a';
        skip(ps);
        if (*ps->p == '=') {
            ps->p++;
            ps->vars[idx] = expr(ps);
        }
        return ps->vars[idx];
    }
    if (*ps->p == '(') {
        long v;
        ps->p++;
        v = expr(ps);
        skip(ps);
        if (*ps->p != ')') {
            fail(ps, "expected )");
            return 0;
        }
        ps->p++;
        return v;
    }
    if (*ps->p == '-') {
        ps->p++;
        return -primary(ps);
    }
    fail(ps, "unexpected character");
    return 0;
}

static int precedence(char op) {
    switch (op) {
    case '<':
    case '>':
        return 1;
    case '+':
    case '-':
        return 2;
    case '*':
    case '/':
    case '%':
        return 3;
    default:
        return 0;
    }
}

static long binary(parser *ps, int min_prec) {
    long lhs = primary(ps);
    for (;;) {
        char op;
        int prec;
        long rhs;
        skip(ps);
        op = *ps->p;
        prec = precedence(op);
        if (prec == 0 || prec < min_prec)
            return lhs;
        ps->p++;
        rhs = binary(ps, prec + 1);
        switch (op) {
        case '+':
            lhs += rhs;
            break;
        case '-':
            lhs -= rhs;
            break;
        case '*':
            lhs *= rhs;
            break;
        case '/':
        case '%':
            if (rhs == 0) {
                fail(ps, "division by zero");
                return 0;
            }
            lhs = op == '/' ? lhs / rhs : lhs % rhs;
            break;
        case '<':
            lhs = lhs < rhs;
            break;
        case '>':
            lhs = lhs > rhs;
            break;
        }
    }
}

static long expr(parser *ps) {
    return binary(ps, 1);
}

int main(void) {
    static const char *const inputs[] = {
        "1 + 2 * 3",
        "(1 + 2) * 3",
        "100 / 7 % 4",
        "-(4 - 10) * -2",
        "x = 6 * 7",
        "x / 2 + y",
        "y = x - 40",
        "x * y - (x > y) + (x < y)",
        "z = (a = 5) * a",
        "2 * (3 + 4",
        "8 / (2 - 2)",
        "1 + $",
        "9223372036854775807 - 1",
        "a + z + x + y",
        "1 2",
    };
    parser ps;
    int i;
    memset(&ps, 0, sizeof ps);
    for (i = 0; i < COUNT_OF(inputs); i++) {
        long v;
        ps.p = inputs[i];
        ps.error = false;
        v = expr(&ps);
        skip(&ps);
        if (!ps.error && *ps.p)
            fail(&ps, "trailing input");
        if (ps.error)
            printf("%-28s error: %s\n", inputs[i], ps.message);
        else
            printf("%-28s = %ld\n", inputs[i], v);
    }
    return 0;
}
