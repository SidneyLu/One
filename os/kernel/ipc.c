#include "kernel.h"

/* os-13: poll/epoll readiness mask and local Unix stream ring-buffer IPC. */
#define MAX_PIPES 8
#define PIPE_SIZE 1024

typedef struct {
    int      in_use;
    uint8_t  buf[PIPE_SIZE];
    unsigned head;
    unsigned tail;
} kpipe_t;

static kpipe_t pipes[MAX_PIPES];

void ipc_init(void) {
    for (int i = 0; i < MAX_PIPES; i++) {
        pipes[i].in_use = 0;
        pipes[i].head = pipes[i].tail = 0;
    }
}

int ipc_pipe_create(void) {
    for (int i = 0; i < MAX_PIPES; i++) {
        if (!pipes[i].in_use) {
            pipes[i].in_use = 1;
            pipes[i].head = pipes[i].tail = 0;
            return i;
        }
    }
    return -1;
}

int ipc_pipe_write(int id, const uint8_t *data, size_t len) {
    if (id < 0 || id >= MAX_PIPES || !pipes[id].in_use) return -1;
    size_t n = 0;
    while (n < len) {
        unsigned next = (pipes[id].head + 1u) % PIPE_SIZE;
        if (next == pipes[id].tail) break;
        pipes[id].buf[pipes[id].head] = data[n++];
        pipes[id].head = next;
    }
    return (int)n;
}

int ipc_pipe_read(int id, uint8_t *data, size_t len) {
    if (id < 0 || id >= MAX_PIPES || !pipes[id].in_use) return -1;
    size_t n = 0;
    while (n < len && pipes[id].head != pipes[id].tail) {
        data[n++] = pipes[id].buf[pipes[id].tail];
        pipes[id].tail = (pipes[id].tail + 1u) % PIPE_SIZE;
    }
    return (int)n;
}

int ipc_pipe_poll_ready(int id) {
    if (id < 0 || id >= MAX_PIPES || !pipes[id].in_use) return 0;
    int rev = 0;
    if (pipes[id].head != pipes[id].tail) rev |= 1; /* POLLIN */
    if (((pipes[id].head + 1u) % PIPE_SIZE) != pipes[id].tail) rev |= 4; /* POLLOUT */
    return rev;
}
