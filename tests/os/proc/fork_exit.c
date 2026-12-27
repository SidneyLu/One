#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    pid_t child = fork();
    int status = 0;
    if (child < 0) {
        perror("fork");
        return 1;
    }
    if (child == 0)
        _exit(42);
    if (waitpid(child, &status, 0) != child)
        return 1;
    printf("exited %d code %d\n", WIFEXITED(status), WIFEXITED(status) ? WEXITSTATUS(status) : -1);
    return 0;
}
