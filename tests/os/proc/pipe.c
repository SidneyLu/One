#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int fd[2];
    char buf[8];
    pid_t child;
    int status = 0;
    if (pipe(fd) < 0)
        return 1;
    child = fork();
    if (child < 0)
        return 1;
    if (child == 0) {
        close(fd[0]);
        if (write(fd[1], "pong", 4) != 4)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], buf, 4) != 4)
        return 1;
    buf[4] = 0;
    if (waitpid(child, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return 1;
    printf("%s\n", buf);
    return 0;
}
