#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
    printf("htons=%x htonl=%x ntohs=%x\n", htons(0x1234), htonl(0x11223344), ntohs(htons(0xabcd)));
    struct in_addr a;
    printf("inet_aton=%d s_addr=%x\n", inet_aton("10.0.2.15", &a), ntohl(a.s_addr));
    printf("inet_ntoa=%s\n", inet_ntoa(a));
    unsigned char raw[4];
    printf("inet_pton=%d %d.%d.%d.%d\n", inet_pton(AF_INET, "192.168.1.200", raw), raw[0], raw[1], raw[2], raw[3]);
    char text[INET_ADDRSTRLEN];
    printf("inet_ntop=%s\n", inet_ntop(AF_INET, raw, text, sizeof text));
    printf("inet_addr=%x bad=%d\n", ntohl(inet_addr("127.0.0.1")), inet_addr("300.1.1.1") == INADDR_NONE);
    int sv[2];
    printf("socketpair=%d\n", socketpair(AF_UNIX, SOCK_STREAM, 0, sv));
    send(sv[0], "ping", 4, 0);
    char buf[16] = {0};
    printf("recv=%zd [%s]\n", recv(sv[1], buf, sizeof buf, 0), buf);
    send(sv[1], "pong", 4, 0);
    memset(buf, 0, sizeof buf);
    printf("recv=%zd [%s]\n", recv(sv[0], buf, sizeof buf, 0), buf);
    shutdown(sv[0], SHUT_WR);
    printf("recv-after-shutdown=%zd\n", recv(sv[1], buf, sizeof buf, 0));
    close(sv[0]);
    close(sv[1]);
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    printf("udp socket=%d bind=%d\n", s >= 0, bind(s, (struct sockaddr *)&addr, sizeof addr));
    socklen_t len = sizeof addr;
    getsockname(s, (struct sockaddr *)&addr, &len);
    sendto(s, "self", 4, 0, (struct sockaddr *)&addr, sizeof addr);
    memset(buf, 0, sizeof buf);
    printf("udp loopback=%zd [%s] port-assigned=%d\n", recvfrom(s, buf, sizeof buf, 0, NULL, NULL), buf, ntohs(addr.sin_port) != 0);
    close(s);
    return 0;
}
