#include <poll.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
    int fd[2];
    struct pollfd pfd;
    char ch = 0;
    if (pipe(fd) < 0)
        return 1;
    pfd.fd = fd[0];
    pfd.events = POLLIN;
    if (poll(&pfd, 1, 0) != 0)
        return 1;
    if (write(fd[1], "Z", 1) != 1)
        return 1;
    if (poll(&pfd, 1, 1000) != 1 || (pfd.revents & POLLIN) == 0)
        return 1;
    if (read(fd[0], &ch, 1) != 1)
        return 1;
    printf("poll %c\n", ch);
    return 0;
}
