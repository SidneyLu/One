#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
    int sv[2];
    char buf[8];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0)
        return 1;
    if (send(sv[0], "unix", 4, 0) != 4)
        return 1;
    if (recv(sv[1], buf, 4, 0) != 4)
        return 1;
    buf[4] = 0;
    printf("%s\n", buf);
    close(sv[0]);
    close(sv[1]);
    return 0;
}
