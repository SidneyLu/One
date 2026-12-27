#include "kernel.h"

/* net-05: DNS query encoder (RFC 1035 A record). */
int dns_encode_qname(const char *host, uint8_t *out, size_t cap) {
    size_t pos = 0;
    const char *p = host;
    while (*p) {
        const char *dot = p;
        while (*dot && *dot != '.') dot++;
        size_t len = (size_t)(dot - p);
        if (len == 0 || len > 63 || pos + 1 + len + 1 >= cap) return -1;
        out[pos++] = (uint8_t)len;
        for (size_t i = 0; i < len; i++) out[pos++] = (uint8_t)p[i];
        p = (*dot == '.') ? dot + 1 : dot;
    }
    if (pos + 1 >= cap) return -1;
    out[pos++] = 0;
    return (int)pos;
}
