#include <stdarg.h>
#include "kernel.h"

static void print_uint(uint64_t val, unsigned base, int pad) {
    static const char digits[] = "0123456789abcdef";
    char buf[32];
    int n = 0;
    if (val == 0) {
        buf[n++] = '0';
    } else {
        while (val != 0 && n < 31) {
            buf[n++] = digits[val % base];
            val /= base;
        }
    }
    while (n < pad && n < 31) {
        buf[n++] = '0';
    }
    while (n > 0) {
        uart_putc(buf[--n]);
    }
}

void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    while (*fmt) {
        if (*fmt != '%') {
            if (*fmt == '\n') uart_putc('\r');
            uart_putc(*fmt++);
            continue;
        }
        fmt++;
        int is_long = 0;
        if (*fmt == 'l') {
            is_long = 1;
            fmt++;
            if (*fmt == 'l') fmt++;
        }
        switch (*fmt) {
        case 'd': {
            int64_t v = is_long ? va_arg(ap, int64_t) : (int64_t)va_arg(ap, int);
            if (v < 0) {
                uart_putc('-');
                print_uint((uint64_t)(-v), 10, 0);
            } else {
                print_uint((uint64_t)v, 10, 0);
            }
            break;
        }
        case 'u': {
            uint64_t v = is_long ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, unsigned int);
            print_uint(v, 10, 0);
            break;
        }
        case 'x': {
            uint64_t v = is_long ? va_arg(ap, uint64_t) : (uint64_t)va_arg(ap, unsigned int);
            print_uint(v, 16, 0);
            break;
        }
        case 'p': {
            uint64_t v = (uint64_t)(uintptr_t)va_arg(ap, void *);
            uart_puts("0x");
            print_uint(v, 16, 16);
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            uart_puts(s ? s : "(null)");
            break;
        }
        case 'c': {
            char c = (char)va_arg(ap, int);
            uart_putc(c);
            break;
        }
        case '%':
            uart_putc('%');
            break;
        default:
            uart_putc('%');
            if (*fmt) uart_putc(*fmt);
            break;
        }
        if (*fmt) fmt++;
    }
    va_end(ap);
}

void panic(const char *msg) {
    kprintf("\nPANIC: %s\n", msg ? msg : "unknown");
    uint64_t fp = (uint64_t)(uintptr_t)__builtin_frame_address(0);
    for (int i = 0; i < 16 && fp != 0; i++) {
        uint64_t *frame = (uint64_t *)(uintptr_t)fp;
        uint64_t next_fp = frame[0];
        uint64_t ret_pc = frame[1];
        kprintf("  [%d] pc=%p\n", i, (void *)(uintptr_t)ret_pc);
        if (next_fp <= fp) break;
        fp = next_fp;
    }
    psci_system_off();
}
