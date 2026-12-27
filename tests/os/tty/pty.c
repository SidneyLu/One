#define _XOPEN_SOURCE 600
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int master = posix_openpt(O_RDWR | O_NOCTTY);
    char name[64];
    char buf[16];
    pid_t child;
    int status = 0;
    int n;
    if (master < 0 || grantpt(master) != 0 || unlockpt(master) != 0)
        return 1;
    snprintf(name, sizeof name, "%s", ptsname(master));
    child = fork();
    if (child < 0)
        return 1;
    if (child == 0) {
        int slave;
        close(master);
        if (setsid() < 0)
            _exit(1);
        slave = open(name, O_RDWR);
        if (slave < 0 || write(slave, "pty-ok\n", 7) != 7)
            _exit(1);
        _exit(0);
    }
    n = (int)read(master, buf, sizeof buf - 1);
    if (n < 0)
        return 1;
    buf[n] = 0;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return 1;
    printf("%s", buf);
    close(master);
    return 0;
}
