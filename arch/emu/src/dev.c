#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emu_internal.h"

#define GICD_BASE   0x08000000ULL
#define GICD_SIZE   0x10000ULL
#define GICC_BASE   0x08010000ULL
#define GICC_SIZE   0x10000ULL
#define UART_BASE   0x09000000ULL
#define UART_SIZE   0x1000ULL
#define VIRTIO_BASE 0x0a000000ULL
#define VIRTIO_END  (VIRTIO_BASE + 7ULL * 0x200ULL)

#define GIC_N_WORDS 4 /* 128 interrupts */

typedef struct {
    /* GICv2 */
    uint32_t gicd_ctlr;
    uint32_t gicd_en[GIC_N_WORDS];
    uint32_t gicd_pend[GIC_N_WORDS];
    uint32_t gicd_level[GIC_N_WORDS];
    uint8_t  gicd_prio[128];
    uint32_t gicd_icfg[8];
    uint32_t gicc_ctlr;
    uint32_t gicc_pmr;
    uint32_t gicc_bpr;

    /* PL011 UART0 */
    uint32_t uart_ibrd;
    uint32_t uart_fbrd;
    uint32_t uart_lcrh;
    uint32_t uart_cr;
    uint32_t uart_imsc;
    uint32_t uart_ris;
} emu_dev_t;

int emu_dev_init(one_emu_t *e) {
    emu_dev_t *d = (emu_dev_t *)calloc(1, sizeof(*d));
    if (!d) return -1;
    d->gicc_pmr = 0xFFu;
    for (int i = 0; i < 128; i++) d->gicd_prio[i] = 0xA0u;
    e->dev = d;
    return 0;
}

void emu_dev_free(one_emu_t *e) {
    free(e->dev);
    e->dev = NULL;
}

int emu_dev_is_mmio(uint64_t paddr) {
    return (paddr >= GICD_BASE && paddr < GICD_BASE + GICD_SIZE) ||
           (paddr >= GICC_BASE && paddr < GICC_BASE + GICC_SIZE) ||
           (paddr >= UART_BASE && paddr < UART_BASE + UART_SIZE) ||
           (paddr >= VIRTIO_BASE && paddr < VIRTIO_END);
}

void emu_dev_set_irq(one_emu_t *e, int intid, int level) {
    emu_dev_t *d = (emu_dev_t *)e->dev;
    if (!d || intid < 0 || intid >= 128) return;
    uint32_t w = (uint32_t)(intid / 32);
    uint32_t b = 1u << (intid % 32);
    if (level) d->gicd_level[w] |= b;
    else d->gicd_level[w] &= ~b;
}

void emu_dev_update_timers(one_emu_t *e) {
    int p_irq = ((e->st.cntp_ctl_el0 & 1ULL) && !(e->st.cntp_ctl_el0 & 2ULL) &&
                 e->cntpct >= e->st.cntp_cval_el0);
    int v_irq = ((e->cntv_ctl_el0 & 1ULL) && !(e->cntv_ctl_el0 & 2ULL) &&
                 e->cntpct >= e->cntv_cval_el0);
    emu_dev_set_irq(e, 30, p_irq);
    emu_dev_set_irq(e, 27, v_irq);
}

static int gic_best_pending(const emu_dev_t *d) {
    if (!d || !(d->gicd_ctlr & 1u) || !(d->gicc_ctlr & 1u)) return 1023;
    int best = 1023;
    uint8_t best_prio = (uint8_t)(d->gicc_pmr & 0xFFu);
    for (int i = 0; i < 128; i++) {
        uint32_t w = (uint32_t)(i / 32);
        uint32_t b = 1u << (i % 32);
        if (!(d->gicd_en[w] & b)) continue;
        if (!((d->gicd_pend[w] | d->gicd_level[w]) & b)) continue;
        if (d->gicd_prio[i] < best_prio) {
            best_prio = d->gicd_prio[i];
            best = i;
        }
    }
    return best;
}

int emu_dev_irq_pending(one_emu_t *e) {
    emu_dev_t *d = (emu_dev_t *)e->dev;
    if (!d) return 0;
    return gic_best_pending(d) != 1023;
}

static uint64_t gicd_mmio(emu_dev_t *d, uint64_t off, int size, int is_write, uint64_t wdata) {
    (void)size;
    if (off == 0x000) { if (is_write) d->gicd_ctlr = (uint32_t)wdata & 1u; return d->gicd_ctlr; }
    if (off == 0x004) { return 2u; /* ITLinesNumber = 2 (96 INTIDs) */ }
    if (off >= 0x100 && off < 0x180) {
        size_t idx = (size_t)((off - 0x100) / 4);
        if (idx < GIC_N_WORDS) { if (is_write) d->gicd_en[idx] |= (uint32_t)wdata; return d->gicd_en[idx]; }
    }
    if (off >= 0x180 && off < 0x200) {
        size_t idx = (size_t)((off - 0x180) / 4);
        if (idx < GIC_N_WORDS) { if (is_write) d->gicd_en[idx] &= ~(uint32_t)wdata; return d->gicd_en[idx]; }
    }
    if (off >= 0x200 && off < 0x280) {
        size_t idx = (size_t)((off - 0x200) / 4);
        if (idx < GIC_N_WORDS) {
            if (is_write) d->gicd_pend[idx] |= (uint32_t)wdata;
            return d->gicd_pend[idx] | d->gicd_level[idx];
        }
    }
    if (off >= 0x280 && off < 0x300) {
        size_t idx = (size_t)((off - 0x280) / 4);
        if (idx < GIC_N_WORDS) {
            if (is_write) d->gicd_pend[idx] &= ~(uint32_t)wdata;
            return d->gicd_pend[idx] | d->gicd_level[idx];
        }
    }
    if (off >= 0x400 && off < 0x480) {
        size_t base = (size_t)(off - 0x400);
        if (is_write) {
            for (int i = 0; i < size && base + (size_t)i < 128; i++)
                d->gicd_prio[base + (size_t)i] = (uint8_t)(wdata >> (i * 8));
            return 0;
        }
        uint64_t v = 0;
        for (int i = 0; i < size && base + (size_t)i < 128; i++)
            v |= (uint64_t)d->gicd_prio[base + (size_t)i] << (i * 8);
        return v;
    }
    if (off >= 0x800 && off < 0x880) return 0; /* ITARGETSRn: RAZ/WI on single CPU */
    if (off >= 0xC00 && off < 0xC20) {
        size_t idx = (size_t)((off - 0xC00) / 4);
        if (idx < 8) { if (is_write) d->gicd_icfg[idx] = (uint32_t)wdata; return d->gicd_icfg[idx]; }
    }
    return 0;
}

static uint64_t gicc_mmio(emu_dev_t *d, uint64_t off, int is_write, uint64_t wdata) {
    if (off == 0x000) { if (is_write) d->gicc_ctlr = (uint32_t)wdata & 1u; return d->gicc_ctlr; }
    if (off == 0x004) { if (is_write) d->gicc_pmr = (uint32_t)wdata & 0xFFu; return d->gicc_pmr; }
    if (off == 0x008) { if (is_write) d->gicc_bpr = (uint32_t)wdata & 7u; return d->gicc_bpr; }
    if (off == 0x00C) {
        int id = gic_best_pending(d);
        if (id != 1023) {
            d->gicd_pend[id / 32] &= ~(1u << (id % 32));
        }
        return (uint64_t)id;
    }
    if (off == 0x010) { return 0; /* EOIR */ }
    return 0;
}

static uint64_t uart_mmio(emu_dev_t *d, uint64_t off, int is_write, uint64_t wdata) {
    switch (off) {
    case 0x000:
        if (is_write) { fputc((int)(wdata & 0xFFu), stdout); fflush(stdout); }
        return 0;
    case 0x018: return 0x90u; /* FR: TXFE | RXFE */
    case 0x024: if (is_write) d->uart_ibrd = (uint32_t)wdata; return d->uart_ibrd;
    case 0x028: if (is_write) d->uart_fbrd = (uint32_t)wdata; return d->uart_fbrd;
    case 0x02C: if (is_write) d->uart_lcrh = (uint32_t)wdata; return d->uart_lcrh;
    case 0x030: if (is_write) d->uart_cr   = (uint32_t)wdata; return d->uart_cr;
    case 0x038: if (is_write) d->uart_imsc = (uint32_t)wdata; return d->uart_imsc;
    case 0x03C: return d->uart_ris;
    case 0x040: return d->uart_ris & d->uart_imsc;
    case 0x044: if (is_write) d->uart_ris &= ~(uint32_t)wdata; return 0;
    default: return 0;
    }
}

uint64_t emu_dev_mmio(one_emu_t *e, uint64_t paddr, int size, int is_write, uint64_t wdata) {
    emu_dev_t *d = (emu_dev_t *)e->dev;
    if (!d) return 0;
    if (paddr >= GICD_BASE && paddr < GICD_BASE + GICD_SIZE)
        return gicd_mmio(d, paddr - GICD_BASE, size, is_write, wdata);
    if (paddr >= GICC_BASE && paddr < GICC_BASE + GICC_SIZE)
        return gicc_mmio(d, paddr - GICC_BASE, is_write, wdata);
    if (paddr >= UART_BASE && paddr < UART_BASE + UART_SIZE)
        return uart_mmio(d, paddr - UART_BASE, is_write, wdata);
    if (paddr >= VIRTIO_BASE && paddr < VIRTIO_END) {
        uint64_t off = (paddr - VIRTIO_BASE) & 0x1FFULL;
        if (!is_write) {
            if (off == 0x000) return 0x74726976u; /* MagicValue "virt" */
            if (off == 0x004) return 2u;          /* Version 2 (modern) */
            if (off == 0x008) return 0u;          /* DeviceID 0 (empty slot) */
            if (off == 0x00C) return 0x554d4551u; /* VendorID "QEMU" */
        }
        return 0;
    }
    return 0;
}

uint64_t one_emu_mmio(one_emu_t *e, uint64_t paddr, int size, int is_write, uint64_t wdata) {
    return e ? emu_dev_mmio(e, paddr, size, is_write, wdata) : 0;
}

void one_emu_set_irq_line(one_emu_t *e, int intid, int level) {
    if (e) emu_dev_set_irq(e, intid, level);
}

int one_emu_irq_pending(one_emu_t *e) {
    return e ? emu_dev_irq_pending(e) : 0;
}
