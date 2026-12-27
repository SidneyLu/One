#include "kernel.h"

/* net-03: IPv4 checksum (RFC 1071) and ICMP echo header helper. */
uint16_t net_checksum(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint32_t sum = 0;
    while (len > 1) {
        sum += ((uint32_t)p[0] << 8) | (uint32_t)p[1];
        p += 2;
        len -= 2;
    }
    if (len == 1) sum += (uint32_t)p[0] << 8;
    while (sum >> 16) sum = (sum & 0xFFFFU) + (sum >> 16);
    return (uint16_t)(~sum & 0xFFFFU);
}

int icmp_handle_echo_request(uint8_t *pkt, size_t len) {
    if (!pkt || len < 8 || pkt[0] != 8) return -1;
    pkt[0] = 0; /* Echo Reply */
    pkt[2] = pkt[3] = 0;
    uint16_t csum = net_checksum(pkt, len);
    pkt[2] = (uint8_t)(csum >> 8);
    pkt[3] = (uint8_t)(csum & 0xFFU);
    return 0;
}
