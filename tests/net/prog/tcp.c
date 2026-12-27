#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int lst = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr;
    socklen_t len = sizeof addr;
    pid_t child;
    int status = 0;
    if (lst < 0)
        return 1;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(0x7f000001);
    if (bind(lst, (struct sockaddr *)&addr, sizeof addr) != 0 || listen(lst, 1) != 0)
        return 1;
    if (getsockname(lst, (struct sockaddr *)&addr, &len) != 0)
        return 1;
    child = fork();
    if (child < 0)
        return 1;
    if (child == 0) {
        int c = socket(AF_INET, SOCK_STREAM, 0);
        char buf[16];
        int n;
        if (c < 0 || connect(c, (struct sockaddr *)&addr, sizeof addr) != 0)
            _exit(1);
        if (send(c, "ping", 4, 0) != 4)
            _exit(1);
        n = (int)recv(c, buf, sizeof buf, 0);
        if (n != 4 || memcmp(buf, "pong", 4) != 0)
            _exit(1);
        _exit(0);
    }
    {
        int c = accept(lst, NULL, NULL);
        char buf[8];
        if (c < 0 || recv(c, buf, 4, 0) != 4 || send(c, "pong", 4, 0) != 4)
            return 1;
        close(c);
    }
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return 1;
    printf("tcp-ok\n");
    close(lst);
    return 0;
}
