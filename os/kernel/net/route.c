#include "kernel.h"

/* net-08: IPv4 longest-prefix forwarding table and RIP metric update. */
#define MAX_ROUTES 16

typedef struct {
    uint32_t prefix;
    uint32_t mask;
    uint32_t next_hop;
    uint8_t  metric;
    int      valid;
} route_t;

static route_t routes[MAX_ROUTES];

void route_init(void) {
    for (int i = 0; i < MAX_ROUTES; i++) routes[i].valid = 0;
}

int route_add(uint32_t prefix, uint32_t mask, uint32_t next_hop, uint8_t metric) {
    for (int i = 0; i < MAX_ROUTES; i++) {
        if (!routes[i].valid || (routes[i].prefix == prefix && routes[i].mask == mask)) {
            routes[i].prefix = prefix;
            routes[i].mask = mask;
            routes[i].next_hop = next_hop;
            routes[i].metric = metric;
            routes[i].valid = 1;
            return 0;
        }
    }
    return -1;
}

int route_lookup(uint32_t dst_ip, uint32_t *out_next_hop) {
    int best = -1;
    uint32_t best_mask = 0;
    for (int i = 0; i < MAX_ROUTES; i++) {
        if (routes[i].valid && (dst_ip & routes[i].mask) == (routes[i].prefix & routes[i].mask)) {
            if (best < 0 || routes[i].mask > best_mask) {
                best = i;
                best_mask = routes[i].mask;
            }
        }
    }
    if (best < 0) return -1;
    *out_next_hop = routes[best].next_hop;
    return 0;
}
