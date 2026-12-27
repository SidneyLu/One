#include "kernel.h"

/* os-12: Signal masks/pending bitmaps and TTY line discipline buffer. */
#define TTY_BUF_SIZE 256

static uint64_t sig_pending = 0;
static uint64_t sig_mask = 0;
static uint64_t sig_handlers[32];

static char tty_buf[TTY_BUF_SIZE];
static unsigned tty_head = 0;
static unsigned tty_tail = 0;

void signal_init(void) {
    sig_pending = 0;
    sig_mask = 0;
    for (int i = 0; i < 32; i++) sig_handlers[i] = 0;
}

int signal_send(int sig) {
    if (sig < 1 || sig >= 32) return -22;
    sig_pending |= (1UL << sig);
    return 0;
}

int signal_set_handler(int sig, uint64_t handler) {
    if (sig < 1 || sig >= 32) return -22;
    sig_handlers[sig] = handler;
    return 0;
}

int signal_pop_pending(void) {
    uint64_t deliverable = sig_pending & ~sig_mask;
    if (!deliverable) return 0;
    for (int i = 1; i < 32; i++) {
        if (deliverable & (1UL << i)) {
            sig_pending &= ~(1UL << i);
            return i;
        }
    }
    return 0;
}

void tty_input_char(char c) {
    if (c == '\x03') { /* Ctrl-C -> SIGINT */
        (void)signal_send(2);
        return;
    }
    unsigned next = (tty_head + 1u) % TTY_BUF_SIZE;
    if (next != tty_tail) {
        tty_buf[tty_head] = c;
        tty_head = next;
    }
}

int tty_read_char(void) {
    if (tty_head == tty_tail) return -1;
    char c = tty_buf[tty_tail];
    tty_tail = (tty_tail + 1u) % TTY_BUF_SIZE;
    return (int)(unsigned char)c;
}
