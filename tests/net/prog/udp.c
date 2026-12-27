#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in addr;
    struct sockaddr_in from;
    socklen_t fromlen = sizeof from;
    char buf[16];
    const char *msg = "udp-ok";
    if (fd < 0)
        return 1;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(0x7f000001);
    addr.sin_port = 0;
    if (bind(fd, (struct sockaddr *)&addr, sizeof addr) != 0)
        return 1;
    fromlen = sizeof addr;
    if (getsockname(fd, (struct sockaddr *)&addr, &fromlen) != 0)
        return 1;
    if (sendto(fd, msg, 6, 0, (struct sockaddr *)&addr, sizeof addr) != 6)
        return 1;
    fromlen = sizeof from;
    if (recvfrom(fd, buf, sizeof buf, 0, (struct sockaddr *)&from, &fromlen) != 6)
        return 1;
    buf[6] = 0;
    printf("%s\n", buf);
    close(fd);
    return 0;
}
