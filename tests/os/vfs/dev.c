#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void) {
    char z[8];
    char junk[4] = {1, 2, 3, 4};
    int n = open("/dev/null", O_RDWR);
    int zfd = open("/dev/zero", O_RDONLY);
    if (n < 0 || zfd < 0)
        return 1;
    if (write(n, junk, 4) != 4 || read(n, junk, 4) != 0)
        return 1;
    if (read(zfd, z, 8) != 8 || memcmp(z, "\0\0\0\0\0\0\0\0", 8) != 0)
        return 1;
    close(n);
    close(zfd);
    printf("null zero\n");
    return 0;
}
