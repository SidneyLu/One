/* net-07: minimal HTTP/1.1 GET responder for OneOS httpd. */
#include <stdio.h>
#include <string.h>

int main(void) {
    static const char resp[] =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/plain\r\n"
        "Content-Length: 14\r\n"
        "\r\n"
        "Hello, OneOS!\n";
    fputs(resp, stdout);
    return 0;
}
