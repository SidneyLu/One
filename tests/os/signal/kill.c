#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    pid_t child = fork();
    int status = 0;
    if (child < 0)
        return 1;
    if (child == 0) {
        sleep(30);
        _exit(0);
    }
    if (kill(child, SIGTERM) != 0)
        return 1;
    if (waitpid(child, &status, 0) != child)
        return 1;
    printf("signaled %d term %d\n", WIFSIGNALED(status), WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM);
    return 0;
}
