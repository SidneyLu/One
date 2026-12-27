#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int p[2];
    pipe(p);
    pid_t parent = getpid();
    pid_t child = fork();
    if (child == 0) {
        char msg[64];
        int n = snprintf(msg, sizeof msg, "child sees parent=%d", getppid() == parent);
        write(p[1], msg, n);
        _exit(5);
    }
    close(p[1]);
    char buf[64] = {0};
    read(p[0], buf, sizeof buf - 1);
    int status;
    pid_t w = waitpid(child, &status, 0);
    printf("%s\n", buf);
    printf("waitpid=%d exited=%d status=%d\n", w == child, WIFEXITED(status), WEXITSTATUS(status));

    child = fork();
    if (child == 0) {
        for (;;)
            sleep(1);
    }
    kill(child, SIGTERM);
    waitpid(child, &status, 0);
    printf("signaled=%d sig=%d\n", WIFSIGNALED(status), WTERMSIG(status));

    pid_t kids[3];
    for (int i = 0; i < 3; i++) {
        kids[i] = fork();
        if (kids[i] == 0)
            exit(10 + i);
    }
    int sum = 0;
    for (int i = 0; i < 3; i++) {
        wait(&status);
        sum += WEXITSTATUS(status);
    }
    printf("wait-sum=%d\n", sum);
    printf("waitpid-nochild=%d\n", waitpid(-1, &status, 0) == -1);
    fflush(stdout);
    return 0;
}
