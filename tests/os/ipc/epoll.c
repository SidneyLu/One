#include <stdio.h>
#include <sys/epoll.h>
#include <unistd.h>

int main(void) {
    int fd[2];
    int ep;
    struct epoll_event ev, out;
    char ch = 0;
    if (pipe(fd) < 0)
        return 1;
    ep = epoll_create1(0);
    if (ep < 0)
        return 1;
    ev.events = EPOLLIN;
    ev.data.fd = fd[0];
    if (epoll_ctl(ep, EPOLL_CTL_ADD, fd[0], &ev) != 0)
        return 1;
    if (write(fd[1], "E", 1) != 1)
        return 1;
    if (epoll_wait(ep, &out, 1, 1000) != 1 || out.data.fd != fd[0])
        return 1;
    if (read(fd[0], &ch, 1) != 1)
        return 1;
    printf("epoll %c\n", ch);
    return 0;
}
