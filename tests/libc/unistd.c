#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

int main(void) {
    printf("mkdir=%d\n", mkdir("dir", 0755));
    printf("mkdir-again=%d\n", mkdir("dir", 0755));
    int fd = open("dir/a.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    printf("open=%d write=%zd\n", fd >= 3, write(fd, "0123456789", 10));
    close(fd);
    fd = open("dir/a.txt", O_RDWR);
    char buf[16] = {0};
    printf("lseek=%ld read=%zd [%s]\n", (long)lseek(fd, 4, SEEK_SET), read(fd, buf, 3), buf);
    struct stat st;
    printf("fstat=%d size=%ld reg=%d\n", fstat(fd, &st), (long)st.st_size, S_ISREG(st.st_mode));
    int fd2 = dup(fd);
    printf("dup-new=%d\n", fd2 > fd);
    printf("dup2=%d\n", dup2(fd, 10));
    close(fd);
    close(fd2);
    close(10);
    printf("stat-dir=%d isdir=%d\n", stat("dir", &st), S_ISDIR(st.st_mode));
    printf("access=%d missing=%d\n", access("dir/a.txt", F_OK), access("dir/none", F_OK));
    for (int i = 0; i < 3; i++) {
        char name[32];
        snprintf(name, sizeof name, "dir/f%d", i);
        close(open(name, O_CREAT | O_WRONLY, 0644));
    }
    DIR *d = opendir("dir");
    char *names[16];
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) && n < 16)
        names[n++] = strdup(e->d_name);
    closedir(d);
    qsort(names, n, sizeof names[0], cmp);
    printf("readdir:");
    for (int i = 0; i < n; i++)
        printf(" %s", names[i]);
    printf("\n");
    char cwd[512];
    printf("getcwd=%d\n", getcwd(cwd, sizeof cwd) != NULL);
    printf("chdir=%d\n", chdir("dir"));
    printf("relative-open=%d\n", access("a.txt", F_OK));
    printf("chdir-back=%d\n", chdir(".."));
    int p[2];
    printf("pipe=%d\n", pipe(p));
    write(p[1], "through the pipe", 16);
    memset(buf, 0, sizeof buf);
    printf("pipe-read=%zd [%s]\n", read(p[0], buf, 15), buf);
    close(p[0]);
    close(p[1]);
    printf("isatty-file=%d\n", isatty(open("dir/a.txt", O_RDONLY)));
    for (int i = 0; i < 3; i++) {
        char name[32];
        snprintf(name, sizeof name, "dir/f%d", i);
        unlink(name);
    }
    printf("unlink=%d rmdir-nonempty=%d\n", unlink("dir/a.txt"), rmdir("dir") == 0);
    return 0;
}
