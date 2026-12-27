#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

int main(void) {
    char *names[16];
    int n = 0;
    DIR *d;
    struct dirent *ent;
    int i;
    int fd;
    if (mkdir("sub", 0755) != 0)
        return 1;
    fd = open("sub/a", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "a", 1) != 1)
        return 1;
    close(fd);
    fd = open("b", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "b", 1) != 1)
        return 1;
    close(fd);
    d = opendir(".");
    if (!d)
        return 1;
    while ((ent = readdir(d)) != NULL) {
        if (n == 16)
            return 1;
        names[n] = strdup(ent->d_name);
        if (!names[n])
            return 1;
        n++;
    }
    closedir(d);
    qsort(names, (size_t)n, sizeof names[0], cmp);
    for (i = 0; i < n; i++) {
        printf("%s\n", names[i]);
        free(names[i]);
    }
    if (unlink("sub/a") != 0 || unlink("b") != 0 || rmdir("sub") != 0)
        return 1;
    return 0;
}
