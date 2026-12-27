#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "emu_internal.h"

#define GDB_MAX_BUF 16384
#define GDB_MAX_BP  64

typedef struct {
    int fd;
    int no_ack;
    uint64_t bps[GDB_MAX_BP];
    size_t bp_count;
} gdb_ctx_t;

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static char hex_digit(unsigned v) {
    return "0123456789abcdef"[v & 0xFu];
}

static void bytes_to_hex(const uint8_t *src, size_t len, char *dst) {
    for (size_t i = 0; i < len; i++) {
        dst[i * 2] = hex_digit(src[i] >> 4);
        dst[i * 2 + 1] = hex_digit(src[i] & 0xFu);
    }
    dst[len * 2] = '\0';
}

static int hex_to_bytes(const char *src, uint8_t *dst, size_t len) {
    for (size_t i = 0; i < len; i++) {
        int hi = hex_val(src[i * 2]);
        int lo = hex_val(src[i * 2 + 1]);
        if (hi < 0 || lo < 0) return -1;
        dst[i] = (uint8_t)((hi << 4) | lo);
    }
    return 0;
}

static void put_le64(uint8_t *dst, uint64_t v) {
    for (int i = 0; i < 8; i++) {
        dst[i] = (uint8_t)(v >> (i * 8));
    }
}

static void put_le32(uint8_t *dst, uint32_t v) {
    for (int i = 0; i < 4; i++) {
        dst[i] = (uint8_t)(v >> (i * 8));
    }
}

static uint64_t get_le64(const uint8_t *src) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v |= ((uint64_t)src[i]) << (i * 8);
    }
    return v;
}

static uint32_t get_le32(const uint8_t *src) {
    return (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

static int send_all(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, 0);
        if (n <= 0) return -1;
        p += n;
        len -= (size_t)n;
    }
    return 0;
}

static int recv_byte(int fd, uint8_t *out) {
    ssize_t n = recv(fd, out, 1, 0);
    return (n == 1) ? 0 : -1;
}

static int send_pkt(gdb_ctx_t *g, const char *payload) {
    size_t len = strlen(payload);
    unsigned sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum = (sum + (unsigned char)payload[i]) & 0xFFu;
    }
    char hdr = '$';
    char trl[3] = {'#', hex_digit(sum >> 4), hex_digit(sum & 0xFu)};
    if (send_all(g->fd, &hdr, 1) != 0 ||
        send_all(g->fd, payload, len) != 0 ||
        send_all(g->fd, trl, 3) != 0) {
        return -1;
    }
    return 0;
}

/* Returns packet length (>= 0), or -1 on EOF/error. */
static int recv_pkt(gdb_ctx_t *g, char *buf, size_t max_len) {
    for (;;) {
        uint8_t c = 0;
        if (recv_byte(g->fd, &c) != 0) return -1;
        if (c == '+') continue;
        if (c == '-') continue;
        if (c == 0x03) {
            buf[0] = '?';
            buf[1] = '\0';
            return 1;
        }
        if (c != '$') continue;

        size_t len = 0;
        unsigned sum = 0;
        int overflow = 0;
        for (;;) {
            if (recv_byte(g->fd, &c) != 0) return -1;
            if (c == '#') break;
            sum = (sum + c) & 0xFFu;
            if (len + 1 < max_len) {
                buf[len++] = (char)c;
            } else {
                overflow = 1;
            }
        }
        uint8_t cs[2];
        if (recv_byte(g->fd, &cs[0]) != 0 || recv_byte(g->fd, &cs[1]) != 0) return -1;
        buf[len] = '\0';
        int hi = hex_val((char)cs[0]);
        int lo = hex_val((char)cs[1]);
        unsigned got = (hi >= 0 && lo >= 0) ? (unsigned)((hi << 4) | lo) : 0x100u;
        if (!overflow && got == sum) {
            if (!g->no_ack) {
                char ack = '+';
                send_all(g->fd, &ack, 1);
            }
            return (int)len;
        } else if (!g->no_ack) {
            char nak = '-';
            send_all(g->fd, &nak, 1);
        }
    }
}

static int has_bp(const gdb_ctx_t *g, uint64_t pc) {
    for (size_t i = 0; i < g->bp_count; i++) {
        if (g->bps[i] == pc) return 1;
    }
    return 0;
}

static void add_bp(gdb_ctx_t *g, uint64_t addr) {
    if (has_bp(g, addr) || g->bp_count >= GDB_MAX_BP) return;
    g->bps[g->bp_count++] = addr;
}

static void del_bp(gdb_ctx_t *g, uint64_t addr) {
    for (size_t i = 0; i < g->bp_count; i++) {
        if (g->bps[i] == addr) {
            g->bps[i] = g->bps[--g->bp_count];
            return;
        }
    }
}

static void handle_g_read(one_emu_t *e, gdb_ctx_t *g) {
    a64_state_t st;
    one_emu_get_state(e, &st);
    uint8_t raw[33 * 8 + 4];
    for (int i = 0; i < 31; i++) {
        put_le64(raw + i * 8, st.x[i]);
    }
    uint64_t sp = (st.pstate & 1u) ? st.sp_el1 : st.sp_el0;
    put_le64(raw + 31 * 8, sp);
    put_le64(raw + 32 * 8, st.pc);
    put_le32(raw + 33 * 8, st.pstate);
    char hex[sizeof(raw) * 2 + 1];
    bytes_to_hex(raw, sizeof(raw), hex);
    send_pkt(g, hex);
}

static void handle_g_write(one_emu_t *e, gdb_ctx_t *g, const char *hex) {
    uint8_t raw[33 * 8 + 4];
    if (strlen(hex) < sizeof(raw) * 2 || hex_to_bytes(hex, raw, sizeof(raw)) != 0) {
        send_pkt(g, "E01");
        return;
    }
    a64_state_t st;
    one_emu_get_state(e, &st);
    for (int i = 0; i < 31; i++) {
        st.x[i] = get_le64(raw + i * 8);
    }
    st.pc = get_le64(raw + 32 * 8);
    st.pstate = get_le32(raw + 33 * 8);
    uint64_t sp = get_le64(raw + 31 * 8);
    if (st.pstate & 1u) {
        st.sp_el1 = sp;
    } else {
        st.sp_el0 = sp;
    }
    one_emu_set_state(e, &st);
    send_pkt(g, "OK");
}

static void handle_p_read(one_emu_t *e, gdb_ctx_t *g, const char *arg) {
    unsigned long reg = strtoul(arg, NULL, 16);
    a64_state_t st;
    one_emu_get_state(e, &st);
    uint8_t raw[8];
    char hex[17];
    if (reg < 31) {
        put_le64(raw, st.x[reg]);
        bytes_to_hex(raw, 8, hex);
    } else if (reg == 31) {
        uint64_t sp = (st.pstate & 1u) ? st.sp_el1 : st.sp_el0;
        put_le64(raw, sp);
        bytes_to_hex(raw, 8, hex);
    } else if (reg == 32) {
        put_le64(raw, st.pc);
        bytes_to_hex(raw, 8, hex);
    } else if (reg == 33) {
        put_le32(raw, st.pstate);
        bytes_to_hex(raw, 4, hex);
    } else {
        send_pkt(g, "E01");
        return;
    }
    send_pkt(g, hex);
}

static int handle_step(one_emu_t *e, gdb_ctx_t *g) {
    int rc = one_emu_step(e, 1);
    if (rc == ONE_EMU_HALTED) {
        char resp[16];
        snprintf(resp, sizeof(resp), "W%02x", one_emu_exit_code(e) & 0xFF);
        send_pkt(g, resp);
        return 1;
    }
    send_pkt(g, "S05");
    return 0;
}

static int handle_continue(one_emu_t *e, gdb_ctx_t *g) {
    for (;;) {
        int rc = one_emu_step(e, 1);
        if (rc == ONE_EMU_HALTED) {
            char resp[16];
            snprintf(resp, sizeof(resp), "W%02x", one_emu_exit_code(e) & 0xFF);
            send_pkt(g, resp);
            return 1;
        }
        if (rc != ONE_EMU_OK) {
            send_pkt(g, "S05");
            return 0;
        }
        if (has_bp(g, e->st.pc)) {
            send_pkt(g, "S05");
            return 0;
        }
    }
}

static int serve_client(one_emu_t *e, int cfd) {
    gdb_ctx_t g;
    memset(&g, 0, sizeof(g));
    g.fd = cfd;

    char pkt[GDB_MAX_BUF];
    int got_any = 0;
    for (;;) {
        int n = recv_pkt(&g, pkt, sizeof(pkt));
        if (n < 0) {
            return got_any ? 1 : 0; /* probe closed without packets -> keep listening */
        }
        got_any = 1;

        if (pkt[0] == '?') {
            send_pkt(&g, "S05");
        } else if (strcmp(pkt, "g") == 0) {
            handle_g_read(e, &g);
        } else if (pkt[0] == 'G') {
            handle_g_write(e, &g, pkt + 1);
        } else if (pkt[0] == 'p') {
            handle_p_read(e, &g, pkt + 1);
        } else if (pkt[0] == 'm') {
            char *comma = strchr(pkt + 1, ',');
            if (!comma) {
                send_pkt(&g, "E01");
                continue;
            }
            uint64_t addr = strtoull(pkt + 1, NULL, 16);
            size_t len = (size_t)strtoull(comma + 1, NULL, 16);
            if (len > (GDB_MAX_BUF - 1) / 2) {
                send_pkt(&g, "E01");
                continue;
            }
            uint8_t data[GDB_MAX_BUF / 2];
            if (one_emu_read_phys(e, addr, data, len) != ONE_EMU_OK) {
                send_pkt(&g, "E01");
                continue;
            }
            char hex[GDB_MAX_BUF];
            bytes_to_hex(data, len, hex);
            send_pkt(&g, hex);
        } else if (pkt[0] == 'M') {
            char *comma = strchr(pkt + 1, ',');
            char *colon = comma ? strchr(comma + 1, ':') : NULL;
            if (!comma || !colon) {
                send_pkt(&g, "E01");
                continue;
            }
            uint64_t addr = strtoull(pkt + 1, NULL, 16);
            size_t len = (size_t)strtoull(comma + 1, NULL, 16);
            if (len > GDB_MAX_BUF / 2 || strlen(colon + 1) < len * 2) {
                send_pkt(&g, "E01");
                continue;
            }
            uint8_t data[GDB_MAX_BUF / 2];
            if (hex_to_bytes(colon + 1, data, len) != 0 ||
                one_emu_write_phys(e, addr, data, len) != ONE_EMU_OK) {
                send_pkt(&g, "E01");
                continue;
            }
            send_pkt(&g, "OK");
        } else if (pkt[0] == 's') {
            if (pkt[1] != '\0') {
                e->st.pc = strtoull(pkt + 1, NULL, 16);
            }
            handle_step(e, &g);
        } else if (pkt[0] == 'c') {
            if (pkt[1] != '\0') {
                e->st.pc = strtoull(pkt + 1, NULL, 16);
            }
            handle_continue(e, &g);
        } else if (strncmp(pkt, "Z0,", 3) == 0) {
            uint64_t addr = strtoull(pkt + 3, NULL, 16);
            add_bp(&g, addr);
            send_pkt(&g, "OK");
        } else if (strncmp(pkt, "z0,", 3) == 0) {
            uint64_t addr = strtoull(pkt + 3, NULL, 16);
            del_bp(&g, addr);
            send_pkt(&g, "OK");
        } else if (strncmp(pkt, "qSupported", 10) == 0) {
            send_pkt(&g, "PacketSize=4000;QStartNoAckMode+;vContSupported+");
        } else if (strcmp(pkt, "QStartNoAckMode") == 0) {
            send_pkt(&g, "OK");
            g.no_ack = 1;
        } else if (strcmp(pkt, "vCont?") == 0) {
            send_pkt(&g, "vCont;c;s;C;S");
        } else if (strncmp(pkt, "vCont;", 6) == 0) {
            char action = pkt[6];
            if (action == 's' || action == 'S') {
                handle_step(e, &g);
            } else if (action == 'c' || action == 'C') {
                handle_continue(e, &g);
            } else {
                send_pkt(&g, "");
            }
        } else if (pkt[0] == 'H') {
            send_pkt(&g, "OK");
        } else if (pkt[0] == 'D') {
            send_pkt(&g, "OK");
            return 1;
        } else if (pkt[0] == 'k') {
            return 1;
        } else {
            send_pkt(&g, "");
        }
    }
}

int emu_gdb_serve(one_emu_t *e, const char *spec) {
    if (!spec || strncmp(spec, "tcp:", 4) != 0) {
        fprintf(stderr, "one-emu: error: invalid --gdb spec '%s' (expected tcp:PORT)\n", spec ? spec : "");
        return 1;
    }
    const char *port_str = spec + 4;
    const char *colon = strrchr(port_str, ':');
    if (colon) {
        port_str = colon + 1;
    }
    long port = strtol(port_str, NULL, 10);
    if (port <= 0 || port > 65535) {
        fprintf(stderr, "one-emu: error: invalid --gdb port '%s'\n", port_str);
        return 1;
    }

    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) {
        perror("one-emu: gdb socket");
        return 1;
    }
    int opt = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons((uint16_t)port);

    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        perror("one-emu: gdb bind");
        close(lfd);
        return 1;
    }
    if (listen(lfd, 4) != 0) {
        perror("one-emu: gdb listen");
        close(lfd);
        return 1;
    }
    fprintf(stderr, "one-emu: gdbstub listening on 127.0.0.1:%ld\n", port);

    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        if (cfd < 0) {
            if (errno == EINTR) continue;
            perror("one-emu: gdb accept");
            close(lfd);
            return 1;
        }
        int done = serve_client(e, cfd);
        close(cfd);
        if (done) break;
    }
    close(lfd);
    return 0;
}
