#include "kernel.h"

/* net-04: UDP header helper and DHCP client lease state. */
typedef struct {
    uint32_t ip;
    uint32_t mask;
    uint32_t gw;
    int      bound;
} dhcp_lease_t;

static dhcp_lease_t lease = { 0, 0, 0, 0 };

void dhcp_set_lease(uint32_t ip, uint32_t mask, uint32_t gw) {
    lease.ip = ip;
    lease.mask = mask;
    lease.gw = gw;
    lease.bound = 1;
}

int dhcp_is_bound(void) {
    return lease.bound;
}

uint32_t dhcp_get_ip(void) {
    return lease.ip;
}
