#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
    int sv[2];
    int file;
    char dummy = 'F';
    char cbuf[CMSG_SPACE(sizeof(int))];
    char payload[8];
    struct msghdr msg;
    struct iovec iov;
    struct cmsghdr *c;
    int got = -1;
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0)
        return 1;
    file = open("box", O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (file < 0 || write(file, "xyz", 3) != 3 || lseek(file, 0, SEEK_SET) != 0)
        return 1;
    memset(&msg, 0, sizeof msg);
    memset(cbuf, 0, sizeof cbuf);
    iov.iov_base = &dummy;
    iov.iov_len = 1;
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = cbuf;
    msg.msg_controllen = sizeof cbuf;
    c = CMSG_FIRSTHDR(&msg);
    c->cmsg_level = SOL_SOCKET;
    c->cmsg_type = SCM_RIGHTS;
    c->cmsg_len = CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(c), &file, sizeof file);
    if (sendmsg(sv[0], &msg, 0) < 0)
        return 1;
    memset(&msg, 0, sizeof msg);
    memset(cbuf, 0, sizeof cbuf);
    iov.iov_base = &dummy;
    iov.iov_len = 1;
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = cbuf;
    msg.msg_controllen = sizeof cbuf;
    if (recvmsg(sv[1], &msg, 0) < 0)
        return 1;
    c = CMSG_FIRSTHDR(&msg);
    if (!c || c->cmsg_type != SCM_RIGHTS)
        return 1;
    memcpy(&got, CMSG_DATA(c), sizeof got);
    if (read(got, payload, 3) != 3)
        return 1;
    payload[3] = 0;
    printf("%s\n", payload);
    close(got);
    close(file);
    unlink("box");
    return 0;
}
