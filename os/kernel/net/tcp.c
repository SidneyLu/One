#include "kernel.h"

/* net-06: TCP state machine (RFC 9293 subset: CLOSED/SYN_SENT/SYN_RECV/ESTABLISHED/FIN_WAIT/CLOSED). */
typedef enum {
    TCP_CLOSED = 0,
    TCP_LISTEN,
    TCP_SYN_SENT,
    TCP_SYN_RECV,
    TCP_ESTABLISHED,
    TCP_FIN_WAIT_1,
    TCP_TIME_WAIT
} tcp_state_t;

typedef struct {
    tcp_state_t state;
    uint32_t    snd_nxt;
    uint32_t    rcv_nxt;
    uint16_t    local_port;
    uint16_t    remote_port;
    uint32_t    remote_ip;
} tcp_conn_t;

#define TCP_MAX_CONNS 8
static tcp_conn_t conns[TCP_MAX_CONNS];

void tcp_init(void) {
    for (int i = 0; i < TCP_MAX_CONNS; i++) conns[i].state = TCP_CLOSED;
}

int tcp_alloc_conn(uint16_t lport) {
    for (int i = 0; i < TCP_MAX_CONNS; i++) {
        if (conns[i].state == TCP_CLOSED) {
            conns[i].state = TCP_LISTEN;
            conns[i].local_port = lport;
            conns[i].snd_nxt = 1000U;
            conns[i].rcv_nxt = 0U;
            return i;
        }
    }
    return -1;
}

int tcp_step(int id, int flag_syn, int flag_ack, int flag_fin, uint32_t seq) {
    if (id < 0 || id >= TCP_MAX_CONNS) return -1;
    tcp_conn_t *c = &conns[id];
    if (c->state == TCP_LISTEN && flag_syn) {
        c->rcv_nxt = seq + 1U;
        c->state = TCP_SYN_RECV;
        return 1; /* send SYN+ACK */
    }
    if (c->state == TCP_SYN_RECV && flag_ack) {
        c->state = TCP_ESTABLISHED;
        return 0;
    }
    if (c->state == TCP_ESTABLISHED && flag_fin) {
        c->rcv_nxt = seq + 1U;
        c->state = TCP_TIME_WAIT;
        return 2; /* send FIN+ACK */
    }
    return 0;
}
