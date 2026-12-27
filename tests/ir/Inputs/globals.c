int printf(const char *fmt, ...);

struct point { int x, y; };
static int counter = 5;
int numbers[5] = {1, 2, 3};
static struct point points[] = {{1, 2}, {3, 4}, {.y = 9}};
static int *ptr = &numbers[2];
static const char message[] = "global message";
static const char *messages[] = {"alpha", "beta", message};

static int next(void) {
    static int calls;
    return ++calls * 10 + counter;
}

int main(void) {
    printf("%d %d %d\n", next(), next(), next());
    printf("numbers=%d %d %d %d ptr=%d\n", numbers[0], numbers[2], numbers[3], numbers[4], *ptr);
    printf("points=%d %d %d\n", points[1].x, points[2].x, points[2].y);
    printf("%s %s %s %c\n", messages[0], messages[1], messages[2], message[7]);
    counter = 100;
    *ptr = 33;
    printf("after=%d %d\n", next(), numbers[2]);
    return 0;
}
