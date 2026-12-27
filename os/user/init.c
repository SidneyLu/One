/* os-06/os-08: OneOS /init user program */
#include <stdio.h>
#include <unistd.h>

int main(void) {
    static const char msg[] = "init: hello from user space\n";
    ssize_t n = write(1, msg, sizeof(msg) - 1);
    return (n < 0) ? 1 : 0;
}
