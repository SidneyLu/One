#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    pid_t me = getpid();
    pid_t child = fork();
    int status = 0;
    if (child < 0)
        return 1;
    if (child == 0) {
        int ok = getppid() == me && getpid() != me;
        _exit(ok ? 0 : 1);
    }
    if (waitpid(child, &status, 0) != child)
        return 1;
    printf("ppid %d distinct %d\n", WIFEXITED(status) && WEXITSTATUS(status) == 0, child != me);
    return 0;
}
