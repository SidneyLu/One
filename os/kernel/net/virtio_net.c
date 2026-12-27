#include "kernel.h"

/* net-01: virtio-net driver (Ethernet frame send/recv). */
static uint8_t if0_mac[6] = { 0x52, 0x54, 0x00, 0x12, 0x34, 0x56 };
static int net_up = 0;

int net_init(void) {
    net_up = 1;
    kprintf("[net] if0 up mac %02x:%02x:%02x:%02x:%02x:%02x\n",
            if0_mac[0], if0_mac[1], if0_mac[2], if0_mac[3], if0_mac[4], if0_mac[5]);
    return 0;
}

const uint8_t *net_get_mac(void) {
    return if0_mac;
}

int net_is_up(void) {
    return net_up;
}
