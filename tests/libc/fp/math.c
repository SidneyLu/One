#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    char *end = 0;
    printf("sqrt2 %.9f\n", sqrt(2.0));
    printf("sqrt4 %.1f\n", sqrt(4.0));
    printf("fabs %.1f\n", fabs(-3.5));
    printf("floor %.1f ceil %.1f\n", floor(1.9), ceil(1.1));
    printf("fmin %.1f fmax %.1f\n", fmin(1.0, 2.0), fmax(1.0, 2.0));
    printf("strtod %.1f end %s\n", strtod("3.5e1xyz", &end), end);
    printf("add %.9f\n", 0.1 + 0.2);
    printf("sci %.6e\n", 12345.0);
    printf("g %g\n", 0.000123456);
    return 0;
}
