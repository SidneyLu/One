#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ONE_USE_SDL2
#include <SDL2/SDL.h>
#endif

#include "emu_internal.h"

#define GICD_BASE   0x08000000ULL
#define GICD_SIZE   0x10000ULL
#define GICC_BASE   0x08010000ULL
#define GICC_SIZE   0x10000ULL
#define UART_BASE   0x09000000ULL
#define UART_SIZE   0x1000ULL
#define VIRTIO_BASE 0x0a000000ULL
#define VIRTIO_END  (VIRTIO_BASE + 32ULL * 0x200ULL)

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

    /* virtio-mmio slot 0: virtio-blk */
    FILE    *blk_fp;
    uint64_t blk_sectors;
    uint32_t v_dev_feat_sel;
    uint32_t v_drv_feat_sel;
    uint32_t v_drv_feat[2];
    uint32_t v_queue_sel;
    uint32_t v_queue_num;
    uint32_t v_queue_ready;
    uint64_t v_queue_desc;
    uint64_t v_queue_avail;
    uint64_t v_queue_used;
    uint32_t v_irq_status;
    uint32_t v_status;
    uint32_t v_config_gen;
    uint16_t v_last_avail;

    /* virtio-mmio slot 1: virtio-net (emu-15) */
    int      net_enabled;
    uint8_t  net_mac[6];
    uint32_t vn_dev_feat_sel;
    uint32_t vn_drv_feat_sel;
    uint32_t vn_drv_feat[2];
    uint32_t vn_queue_sel;
    uint32_t vn_queue_num[2];
    uint32_t vn_queue_ready[2];
    uint64_t vn_queue_desc[2];
    uint64_t vn_queue_avail[2];
    uint64_t vn_queue_used[2];
    uint32_t vn_irq_status;
    uint32_t vn_status;
    uint16_t vn_last_avail[2];
    FILE    *pcap_fp;
    /* virtio-mmio slot 2: virtio-gpu 2D (emu-16), slots 3/4: virtio-input */
    int      gui_enabled;
    uint32_t vg_status;
    uint32_t vg_irq_status;
    uint32_t vg_dev_feat_sel;
    uint32_t vg_drv_feat_sel;
    uint32_t vg_queue_sel;
    uint32_t vg_queue_num;
    uint32_t vg_queue_ready;
    uint64_t vg_queue_desc;
    uint64_t vg_queue_avail;
    uint64_t vg_queue_used;
    uint32_t fb_width;
    uint32_t fb_height;
    uint64_t vg_backing_pa;
    uint32_t vg_backing_len;
    uint16_t vg_last_avail;
    uint32_t *vg_host_fb;
#ifdef ONE_USE_SDL2
    SDL_Window   *sdl_win;
    SDL_Renderer *sdl_ren;
    SDL_Texture  *sdl_tex;
#endif
    /* virtio-input slots 3 (keyboard) and 4 (tablet) */
    struct {
        uint32_t dev_feat_sel;
        uint32_t drv_feat_sel;
        uint32_t queue_sel;
        uint32_t queue_num;
        uint32_t queue_ready;
        uint64_t queue_desc;
        uint64_t queue_avail;
        uint64_t queue_used;
        uint32_t irq_status;
        uint32_t status;
        uint16_t last_avail;
    } vi[2];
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
    emu_dev_t *d = (emu_dev_t *)e->dev;
    if (d && d->blk_fp) fclose(d->blk_fp);
    if (d && d->pcap_fp) fclose(d->pcap_fp);
    if (d) {
#ifdef ONE_USE_SDL2
        if (d->sdl_tex) SDL_DestroyTexture(d->sdl_tex);
        if (d->sdl_ren) SDL_DestroyRenderer(d->sdl_ren);
        if (d->sdl_win) SDL_DestroyWindow(d->sdl_win);
        SDL_Quit();
#endif
        free(d->vg_host_fb);
    }
    free(d);
    e->dev = NULL;
}

int emu_dev_attach_net(one_emu_t *e, const char *spec, const char *pcap_path) {
    emu_dev_t *d = (emu_dev_t *)e->dev;
    if (!d || !spec) return -1;
    d->net_enabled = 1;
    /* Default MAC: 52:54:00:12:34:56 (docs/spec/oneos-contract.md §1). */
    d->net_mac[0] = 0x52; d->net_mac[1] = 0x54; d->net_mac[2] = 0x00;
    d->net_mac[3] = 0x12; d->net_mac[4] = 0x34; d->net_mac[5] = 0x56;
    if (pcap_path) {
        d->pcap_fp = fopen(pcap_path, "wb");
        if (d->pcap_fp) {
            uint32_t ghdr[6] = { 0xA1B2C3D4u, 0x00040002u, 0u, 0u, 65535u, 1u };
            (void)fwrite(ghdr, 1, sizeof(ghdr), d->pcap_fp);
            fflush(d->pcap_fp);
        }
    }
    return 0;
}

int emu_dev_attach_disk(one_emu_t *e, const char *path) {
    emu_dev_t *d = (emu_dev_t *)e->dev;
    if (!d || !path) return -1;
    FILE *fp = fopen(path, "r+b");
    if (!fp) return -1;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return -1; }
    long sz = ftell(fp);
    if (sz < 0) { fclose(fp); return -1; }
    if (d->blk_fp) fclose(d->blk_fp);
    d->blk_fp = fp;
    d->blk_sectors = (uint64_t)sz / 512ULL;
    return 0;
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

#define VIRTIO_BLK_INTID   48
#define VIRTIO_QUEUE_MAX   256u
#define VIRTIO_DESC_F_NEXT 1u
#define VIRTIO_DESC_F_WR   2u
#define VIRTIO_BLK_T_IN    0u
#define VIRTIO_BLK_T_OUT   1u
#define VIRTIO_BLK_T_FLUSH 4u

static int virtio_read_bytes(one_emu_t *e, uint64_t pa, void *buf, uint32_t len) {
    return (one_emu_read_phys(e, pa, buf, len) == ONE_EMU_OK) ? 0 : -1;
}

static int virtio_write_bytes(one_emu_t *e, uint64_t pa, const void *buf, uint32_t len) {
    return (one_emu_write_phys(e, pa, buf, len) == ONE_EMU_OK) ? 0 : -1;
}

static int v_rd16(one_emu_t *e, uint64_t pa, uint16_t *out) { return one_emu_read_phys(e, pa, out, 2); }
static int v_rd32(one_emu_t *e, uint64_t pa, uint32_t *out) { return one_emu_read_phys(e, pa, out, 4); }
static int v_rd64(one_emu_t *e, uint64_t pa, uint64_t *out) { return one_emu_read_phys(e, pa, out, 8); }
static void v_wr8(one_emu_t *e, uint64_t pa, uint8_t v)   { (void)one_emu_write_phys(e, pa, &v, 1); }
static void v_wr16(one_emu_t *e, uint64_t pa, uint16_t v) { (void)one_emu_write_phys(e, pa, &v, 2); }
static void v_wr32(one_emu_t *e, uint64_t pa, uint32_t v) { (void)one_emu_write_phys(e, pa, &v, 4); }

static void virtio_blk_process_queue(one_emu_t *e, emu_dev_t *d) {
    if (!d->blk_fp || !d->v_queue_ready || d->v_queue_num == 0) return;
    if (!(d->v_status & 0x04u)) return; /* DRIVER_OK */

    uint16_t avail_idx = 0;
    if (v_rd16(e, d->v_queue_avail + 2, &avail_idx) != ONE_EMU_OK) return;

    int completed = 0;
    while (d->v_last_avail != avail_idx) {
        uint16_t slot = (uint16_t)(d->v_last_avail % d->v_queue_num);
        uint16_t head = 0;
        if (v_rd16(e, d->v_queue_avail + 4 + (uint64_t)slot * 2, &head) != ONE_EMU_OK)
            break;

        /* Walk descriptor chain: header (16B), data (0..N), status (1B). */
        uint16_t idx = head;
        uint64_t hdr_addr = 0, status_addr = 0;
        uint32_t hdr_len = 0, status_len = 0;
        struct { uint64_t addr; uint32_t len; uint16_t flags; } data[16];
        int ndata = 0;
        int step = 0;

        for (int iter = 0; iter < (int)VIRTIO_QUEUE_MAX; iter++) {
            uint64_t daddr = d->v_queue_desc + (uint64_t)idx * 16ULL;
            uint64_t addr = 0;
            uint32_t len = 0;
            uint16_t flags = 0, next = 0;
            if (v_rd64(e, daddr, &addr) != ONE_EMU_OK ||
                v_rd32(e, daddr + 8, &len) != ONE_EMU_OK ||
                v_rd16(e, daddr + 12, &flags) != ONE_EMU_OK ||
                v_rd16(e, daddr + 14, &next) != ONE_EMU_OK)
                break;

            if (step == 0) {
                hdr_addr = addr;
                hdr_len = len;
            } else if (!(flags & VIRTIO_DESC_F_NEXT)) {
                status_addr = addr;
                status_len = len;
            } else if (ndata < 16) {
                data[ndata].addr = addr;
                data[ndata].len = len;
                data[ndata].flags = flags;
                ndata++;
            }
            step++;
            if (!(flags & VIRTIO_DESC_F_NEXT)) break;
            idx = next;
        }

        uint8_t status_byte = 1; /* VIRTIO_BLK_S_IOERR */
        uint32_t written_len = 0;
        if (hdr_len >= 16 && status_len >= 1) {
            uint32_t req_type = 0;
            uint64_t sector = 0;
            if (v_rd32(e, hdr_addr, &req_type) == ONE_EMU_OK &&
                v_rd64(e, hdr_addr + 8, &sector) == ONE_EMU_OK) {
                if (req_type == VIRTIO_BLK_T_FLUSH) {
                    fflush(d->blk_fp);
                    status_byte = 0;
                } else if (req_type == VIRTIO_BLK_T_IN || req_type == VIRTIO_BLK_T_OUT) {
                    uint64_t off = sector * 512ULL;
                    int ok = (fseek(d->blk_fp, (long)off, SEEK_SET) == 0);
                    for (int i = 0; ok && i < ndata; i++) {
                        uint8_t *tmp = (uint8_t *)malloc(data[i].len);
                        if (!tmp) { ok = 0; break; }
                        if (req_type == VIRTIO_BLK_T_IN) {
                            size_t n = fread(tmp, 1, data[i].len, d->blk_fp);
                            if (n < data[i].len) memset(tmp + n, 0, data[i].len - n);
                            if (virtio_write_bytes(e, data[i].addr, tmp, data[i].len) != 0) ok = 0;
                            else written_len += data[i].len;
                        } else {
                            if (virtio_read_bytes(e, data[i].addr, tmp, data[i].len) != 0) ok = 0;
                            else if (fwrite(tmp, 1, data[i].len, d->blk_fp) != data[i].len) ok = 0;
                        }
                        free(tmp);
                    }
                    if (req_type == VIRTIO_BLK_T_OUT && ok) fflush(d->blk_fp);
                    status_byte = ok ? 0u : 1u;
                } else {
                    status_byte = 2u; /* VIRTIO_BLK_S_UNSUPP */
                }
            }
            v_wr8(e, status_addr, status_byte);
            written_len += 1u;
        }

        uint16_t used_idx = 0;
        v_rd16(e, d->v_queue_used + 2, &used_idx);
        uint64_t elem = d->v_queue_used + 4 + (uint64_t)(used_idx % d->v_queue_num) * 8ULL;
        v_wr32(e, elem, (uint32_t)head);
        v_wr32(e, elem + 4, written_len);
        v_wr16(e, d->v_queue_used + 2, (uint16_t)(used_idx + 1u));

        d->v_last_avail++;
        completed = 1;
    }

    if (completed) {
        d->v_irq_status |= 1u;
        emu_dev_set_irq(e, VIRTIO_BLK_INTID, 1);
    }
}

static uint64_t virtio_mmio_blk(one_emu_t *e, emu_dev_t *d, uint64_t off, int size, int is_write, uint64_t wdata) {
    if (off >= 0x100) {
        /* virtio-blk config space: capacity (uint64_t at 0x100). */
        uint64_t coff = off - 0x100;
        if (!is_write && coff < 8) {
            uint64_t v = d->blk_sectors >> (coff * 8);
            if (size == 1) return v & 0xFFu;
            if (size == 2) return v & 0xFFFFu;
            if (size == 4) return v & 0xFFFFFFFFu;
            return v;
        }
        return 0;
    }
    if (!is_write) {
        switch (off) {
        case 0x000: return 0x74726976u; /* MagicValue "virt" */
        case 0x004: return 2u;          /* Version 2 */
        case 0x008: return 2u;          /* DeviceID: 2 = block */
        case 0x00C: return 0x554d4551u; /* VendorID "QEMU" */
        case 0x010:
            if (d->v_dev_feat_sel == 1u) return 1u; /* VIRTIO_F_VERSION_1 (bit 32) */
            return 0u;
        case 0x034: return VIRTIO_QUEUE_MAX;
        case 0x044: return d->v_queue_ready;
        case 0x060: return d->v_irq_status;
        case 0x070: return d->v_status;
        case 0x0FC: return d->v_config_gen;
        default: return 0;
        }
    }
    switch (off) {
    case 0x014: d->v_dev_feat_sel = (uint32_t)wdata; break;
    case 0x020:
        if (d->v_drv_feat_sel < 2u) d->v_drv_feat[d->v_drv_feat_sel] = (uint32_t)wdata;
        break;
    case 0x024: d->v_drv_feat_sel = (uint32_t)wdata; break;
    case 0x030: d->v_queue_sel = (uint32_t)wdata; break;
    case 0x038: d->v_queue_num = (uint32_t)wdata; break;
    case 0x044: d->v_queue_ready = (uint32_t)wdata & 1u; break;
    case 0x050: virtio_blk_process_queue(e, d); break;
    case 0x064:
        d->v_irq_status &= ~(uint32_t)wdata;
        if (d->v_irq_status == 0) emu_dev_set_irq(e, VIRTIO_BLK_INTID, 0);
        break;
    case 0x070:
        d->v_status = (uint32_t)wdata;
        if (d->v_status == 0) {
            d->v_queue_ready = 0;
            d->v_irq_status = 0;
            d->v_last_avail = 0;
            d->v_queue_desc = d->v_queue_avail = d->v_queue_used = 0;
            emu_dev_set_irq(e, VIRTIO_BLK_INTID, 0);
        }
        break;
    case 0x080: d->v_queue_desc  = (d->v_queue_desc  & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x084: d->v_queue_desc  = (d->v_queue_desc  & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    case 0x090: d->v_queue_avail = (d->v_queue_avail & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x094: d->v_queue_avail = (d->v_queue_avail & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    case 0x0A0: d->v_queue_used  = (d->v_queue_used  & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x0A4: d->v_queue_used  = (d->v_queue_used  & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    default: break;
    }
    return 0;
}

#define VIRTIO_NET_INTID 49

static uint64_t virtio_mmio_net(one_emu_t *e, emu_dev_t *d, uint64_t off, int size, int is_write, uint64_t wdata) {
    (void)size;
    if (off >= 0x100) {
        uint64_t coff = off - 0x100;
        if (!is_write && coff < 6) return d->net_mac[coff];
        if (!is_write && coff == 6) return 1u; /* VIRTIO_NET_S_LINK_UP */
        return 0;
    }
    if (!is_write) {
        switch (off) {
        case 0x000: return 0x74726976u;
        case 0x004: return 2u;
        case 0x008: return 1u;          /* DeviceID: 1 = network */
        case 0x00C: return 0x554d4551u;
        case 0x010:
            if (d->vn_dev_feat_sel == 0u) return (1u << 5); /* VIRTIO_NET_F_MAC */
            if (d->vn_dev_feat_sel == 1u) return 1u;        /* VIRTIO_F_VERSION_1 */
            return 0u;
        case 0x034: return VIRTIO_QUEUE_MAX;
        case 0x044: return (d->vn_queue_sel < 2u) ? d->vn_queue_ready[d->vn_queue_sel] : 0u;
        case 0x060: return d->vn_irq_status;
        case 0x070: return d->vn_status;
        default: return 0;
        }
    }
    uint32_t q = (d->vn_queue_sel < 2u) ? d->vn_queue_sel : 0u;
    switch (off) {
    case 0x014: d->vn_dev_feat_sel = (uint32_t)wdata; break;
    case 0x020: if (d->vn_drv_feat_sel < 2u) d->vn_drv_feat[d->vn_drv_feat_sel] = (uint32_t)wdata; break;
    case 0x024: d->vn_drv_feat_sel = (uint32_t)wdata; break;
    case 0x030: d->vn_queue_sel = (uint32_t)wdata; break;
    case 0x038: d->vn_queue_num[q] = (uint32_t)wdata; break;
    case 0x044: d->vn_queue_ready[q] = (uint32_t)wdata & 1u; break;
    case 0x050:
        if (wdata == 1u && d->vn_queue_ready[1]) {
            /* Drain TX queue (complete descriptors and raise INTID 49). */
            uint16_t avail_idx = 0;
            if (v_rd16(e, d->vn_queue_avail[1] + 2, &avail_idx) == ONE_EMU_OK && d->vn_queue_num[1] > 0) {
                while (d->vn_last_avail[1] != avail_idx) {
                    uint16_t slot = (uint16_t)(d->vn_last_avail[1] % d->vn_queue_num[1]);
                    uint16_t head = 0;
                    v_rd16(e, d->vn_queue_avail[1] + 4 + (uint64_t)slot * 2, &head);
                    uint16_t used_idx = 0;
                    v_rd16(e, d->vn_queue_used[1] + 2, &used_idx);
                    uint64_t elem = d->vn_queue_used[1] + 4 + (uint64_t)(used_idx % d->vn_queue_num[1]) * 8ULL;
                    v_wr32(e, elem, (uint32_t)head);
                    v_wr32(e, elem + 4, 0u);
                    v_wr16(e, d->vn_queue_used[1] + 2, (uint16_t)(used_idx + 1u));
                    d->vn_last_avail[1]++;
                    d->vn_irq_status |= 1u;
                    emu_dev_set_irq(e, VIRTIO_NET_INTID, 1);
                }
            }
        }
        break;
    case 0x064:
        d->vn_irq_status &= ~(uint32_t)wdata;
        if (d->vn_irq_status == 0) emu_dev_set_irq(e, VIRTIO_NET_INTID, 0);
        break;
    case 0x070:
        d->vn_status = (uint32_t)wdata;
        if (d->vn_status == 0) {
            d->vn_irq_status = 0;
            d->vn_queue_ready[0] = d->vn_queue_ready[1] = 0;
            d->vn_last_avail[0] = d->vn_last_avail[1] = 0;
            emu_dev_set_irq(e, VIRTIO_NET_INTID, 0);
        }
        break;
    case 0x080: d->vn_queue_desc[q]  = (d->vn_queue_desc[q]  & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x084: d->vn_queue_desc[q]  = (d->vn_queue_desc[q]  & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    case 0x090: d->vn_queue_avail[q] = (d->vn_queue_avail[q] & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x094: d->vn_queue_avail[q] = (d->vn_queue_avail[q] & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    case 0x0A0: d->vn_queue_used[q]  = (d->vn_queue_used[q]  & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x0A4: d->vn_queue_used[q]  = (d->vn_queue_used[q]  & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    default: break;
    }
    return 0;
}

int emu_dev_enable_gui(one_emu_t *e, int enable) {
    emu_dev_t *d = (emu_dev_t *)e->dev;
    if (!d) return -1;
    d->gui_enabled = enable;
    d->fb_width = 1024u;
    d->fb_height = 768u;
    if (enable && !d->vg_host_fb) {
        d->vg_host_fb = (uint32_t *)calloc((size_t)d->fb_width * (size_t)d->fb_height, 4u);
    }
#ifdef ONE_USE_SDL2
    if (enable && !d->sdl_win) {
        if (SDL_Init(SDL_INIT_VIDEO) == 0) {
            d->sdl_win = SDL_CreateWindow("OneOS - one-emu",
                SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                (int)d->fb_width, (int)d->fb_height, SDL_WINDOW_SHOWN);
            if (d->sdl_win) {
                d->sdl_ren = SDL_CreateRenderer(d->sdl_win, -1, SDL_RENDERER_SOFTWARE);
                if (d->sdl_ren) {
                    d->sdl_tex = SDL_CreateTexture(d->sdl_ren, SDL_PIXELFORMAT_ARGB8888,
                        SDL_TEXTUREACCESS_STREAMING, (int)d->fb_width, (int)d->fb_height);
                }
            }
        }
    }
#endif
    return 0;
}

static void virtio_gpu_present(emu_dev_t *d) {
#ifdef ONE_USE_SDL2
    if (d->sdl_tex && d->sdl_ren && d->vg_host_fb) {
        SDL_UpdateTexture(d->sdl_tex, NULL, d->vg_host_fb, (int)(d->fb_width * 4u));
        SDL_RenderClear(d->sdl_ren);
        SDL_RenderCopy(d->sdl_ren, d->sdl_tex, NULL, NULL);
        SDL_RenderPresent(d->sdl_ren);
    }
#else
    (void)d;
#endif
}

static void virtio_gpu_process_queue(one_emu_t *e, emu_dev_t *d) {
    if (!d->vg_queue_ready || d->vg_queue_num == 0) return;
    uint16_t avail_idx = 0;
    if (v_rd16(e, d->vg_queue_avail + 2, &avail_idx) != ONE_EMU_OK) return;
    while (d->vg_last_avail != avail_idx) {
        uint16_t slot = (uint16_t)(d->vg_last_avail % d->vg_queue_num);
        uint16_t head = 0;
        if (v_rd16(e, d->vg_queue_avail + 4 + (uint64_t)slot * 2, &head) != ONE_EMU_OK) break;

        uint64_t d0 = d->vg_queue_desc + (uint64_t)head * 16ULL;
        uint64_t cmd_addr = 0; uint32_t cmd_len = 0; uint16_t flags = 0, next = 0;
        v_rd64(e, d0, &cmd_addr); v_rd32(e, d0 + 8, &cmd_len);
        v_rd16(e, d0 + 12, &flags); v_rd16(e, d0 + 14, &next);

        uint32_t cmd_type = 0;
        v_rd32(e, cmd_addr, &cmd_type);
        if (cmd_type == 0x0101u) { /* RESOURCE_CREATE_2D */
            uint32_t w = 0, h = 0;
            v_rd32(e, cmd_addr + 32, &w);
            v_rd32(e, cmd_addr + 36, &h);
            if (w > 0 && h > 0) { d->fb_width = w; d->fb_height = h; }
        } else if (cmd_type == 0x0106u) { /* RESOURCE_ATTACH_BACKING */
            uint64_t pa = 0; uint32_t len = 0;
            v_rd64(e, cmd_addr + 32, &pa);
            v_rd32(e, cmd_addr + 40, &len);
            d->vg_backing_pa = pa;
            d->vg_backing_len = len;
        } else if (cmd_type == 0x0105u && d->vg_backing_pa && d->vg_host_fb) { /* TRANSFER_TO_HOST_2D */
            uint32_t bytes = d->fb_width * d->fb_height * 4u;
            if (bytes > d->vg_backing_len && d->vg_backing_len > 0) bytes = d->vg_backing_len;
            (void)one_emu_read_phys(e, d->vg_backing_pa, d->vg_host_fb, bytes);
        } else if (cmd_type == 0x0104u) { /* RESOURCE_FLUSH */
            virtio_gpu_present(d);
        }

        if (flags & VIRTIO_DESC_F_NEXT) {
            uint64_t d1 = d->vg_queue_desc + (uint64_t)next * 16ULL;
            uint64_t resp_addr = 0;
            v_rd64(e, d1, &resp_addr);
            v_wr32(e, resp_addr, 0x1100u); /* VIRTIO_GPU_RESP_OK_NODATA */
        }

        uint16_t used_idx = 0;
        v_rd16(e, d->vg_queue_used + 2, &used_idx);
        uint64_t elem = d->vg_queue_used + 4 + (uint64_t)(used_idx % d->vg_queue_num) * 8ULL;
        v_wr32(e, elem, (uint32_t)head);
        v_wr32(e, elem + 4, 24u);
        v_wr16(e, d->vg_queue_used + 2, (uint16_t)(used_idx + 1u));
        d->vg_last_avail++;
        d->vg_irq_status |= 1u;
    }
}

#ifdef ONE_USE_SDL2
static void virtio_input_push(one_emu_t *e, emu_dev_t *d, int idx, uint16_t type, uint16_t code, int32_t value) {
    if (idx < 0 || idx > 1 || !d->vi[idx].queue_ready || d->vi[idx].queue_num == 0) return;
    uint16_t avail_idx = 0;
    if (v_rd16(e, d->vi[idx].queue_avail + 2, &avail_idx) != ONE_EMU_OK) return;
    if (d->vi[idx].last_avail == avail_idx) return; /* no free event buffer */

    uint16_t slot = (uint16_t)(d->vi[idx].last_avail % d->vi[idx].queue_num);
    uint16_t head = 0;
    if (v_rd16(e, d->vi[idx].queue_avail + 4 + (uint64_t)slot * 2, &head) != ONE_EMU_OK) return;

    uint64_t desc_addr = d->vi[idx].queue_desc + (uint64_t)head * 16ULL;
    uint64_t buf_pa = 0;
    if (v_rd64(e, desc_addr, &buf_pa) != ONE_EMU_OK) return;

    struct { uint16_t type; uint16_t code; int32_t value; } ev = { type, code, value };
    (void)one_emu_write_phys(e, buf_pa, &ev, sizeof(ev));

    uint16_t used_idx = 0;
    v_rd16(e, d->vi[idx].queue_used + 2, &used_idx);
    uint64_t elem = d->vi[idx].queue_used + 4 + (uint64_t)(used_idx % d->vi[idx].queue_num) * 8ULL;
    v_wr32(e, elem, (uint32_t)head);
    v_wr32(e, elem + 4, (uint32_t)sizeof(ev));
    v_wr16(e, d->vi[idx].queue_used + 2, (uint16_t)(used_idx + 1u));
    d->vi[idx].last_avail++;
    d->vi[idx].irq_status |= 1u;
}

static uint16_t sdl_key_to_evdev(SDL_Keycode sym) {
    switch (sym) {
    case SDLK_q: return 16; case SDLK_w: return 17; case SDLK_e: return 18; case SDLK_r: return 19;
    case SDLK_t: return 20; case SDLK_y: return 21; case SDLK_u: return 22; case SDLK_i: return 23;
    case SDLK_o: return 24; case SDLK_p: return 25;
    case SDLK_a: return 30; case SDLK_s: return 31; case SDLK_d: return 32; case SDLK_f: return 33;
    case SDLK_g: return 34; case SDLK_h: return 35; case SDLK_j: return 36; case SDLK_k: return 37;
    case SDLK_l: return 38;
    case SDLK_z: return 44; case SDLK_x: return 45; case SDLK_c: return 46; case SDLK_v: return 47;
    case SDLK_b: return 48; case SDLK_n: return 49; case SDLK_m: return 50;
    case SDLK_SPACE:     return 57;
    case SDLK_BACKSPACE: return 14;
    case SDLK_RETURN:    return 28;
    default: return 0;
    }
}
#endif

void emu_dev_poll_gui(one_emu_t *e, int *should_quit) {
#ifdef ONE_USE_SDL2
    emu_dev_t *d = (emu_dev_t *)e->dev;
    if (!d || !d->sdl_win) return;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT && should_quit) {
            *should_quit = 1;
        } else if (ev.type == SDL_MOUSEMOTION) {
            int32_t ax = (int32_t)((ev.motion.x * 32767) / (d->fb_width > 1 ? (int)(d->fb_width - 1) : 1023));
            int32_t ay = (int32_t)((ev.motion.y * 32767) / (d->fb_height > 1 ? (int)(d->fb_height - 1) : 767));
            if (ax < 0) ax = 0;
            if (ax > 32767) ax = 32767;
            if (ay < 0) ay = 0;
            if (ay > 32767) ay = 32767;
            virtio_input_push(e, d, 1, 3, 0, ax); /* EV_ABS ABS_X */
            virtio_input_push(e, d, 1, 3, 1, ay); /* EV_ABS ABS_Y */
        } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
            virtio_input_push(e, d, 1, 1, 0x110, 1); /* BTN_LEFT press */
        } else if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) {
            virtio_input_push(e, d, 1, 1, 0x110, 0); /* BTN_LEFT release */
        } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
            uint16_t kc = sdl_key_to_evdev(ev.key.keysym.sym);
            if (kc) virtio_input_push(e, d, 0, 1, kc, 1);
        } else if (ev.type == SDL_KEYUP) {
            uint16_t kc = sdl_key_to_evdev(ev.key.keysym.sym);
            if (kc) virtio_input_push(e, d, 0, 1, kc, 0);
        }
    }
#else
    (void)e; (void)should_quit;
#endif
}

static uint64_t virtio_mmio_gpu(one_emu_t *e, emu_dev_t *d, uint64_t off, int is_write, uint64_t wdata) {
    if (!is_write) {
        switch (off) {
        case 0x000: return 0x74726976u;
        case 0x004: return 2u;
        case 0x008: return 16u; /* DeviceID: 16 = GPU */
        case 0x00C: return 0x554d4551u;
        case 0x010: return (d->vg_dev_feat_sel == 1u) ? 1u : 0u; /* VIRTIO_F_VERSION_1 */
        case 0x034: return VIRTIO_QUEUE_MAX;
        case 0x044: return d->vg_queue_ready;
        case 0x060: return d->vg_irq_status;
        case 0x070: return d->vg_status;
        default: return 0;
        }
    }
    switch (off) {
    case 0x014: d->vg_dev_feat_sel = (uint32_t)wdata; break;
    case 0x024: d->vg_drv_feat_sel = (uint32_t)wdata; break;
    case 0x030: d->vg_queue_sel = (uint32_t)wdata; break;
    case 0x038: d->vg_queue_num = (uint32_t)wdata; break;
    case 0x044: d->vg_queue_ready = (uint32_t)wdata & 1u; break;
    case 0x050: virtio_gpu_process_queue(e, d); break;
    case 0x064: d->vg_irq_status &= ~(uint32_t)wdata; break;
    case 0x070: d->vg_status = (uint32_t)wdata; break;
    case 0x080: d->vg_queue_desc  = (d->vg_queue_desc  & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x084: d->vg_queue_desc  = (d->vg_queue_desc  & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    case 0x090: d->vg_queue_avail = (d->vg_queue_avail & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x094: d->vg_queue_avail = (d->vg_queue_avail & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    case 0x0A0: d->vg_queue_used  = (d->vg_queue_used  & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x0A4: d->vg_queue_used  = (d->vg_queue_used  & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    default: break;
    }
    return 0;
}

static uint64_t virtio_mmio_input(emu_dev_t *d, int idx, uint64_t off, int is_write, uint64_t wdata) {
    if (idx < 0 || idx > 1) return 0;
    if (!is_write) {
        switch (off) {
        case 0x000: return 0x74726976u;
        case 0x004: return 2u;
        case 0x008: return 18u; /* DeviceID: 18 = input */
        case 0x00C: return 0x554d4551u;
        case 0x010: return (d->vi[idx].dev_feat_sel == 1u) ? 1u : 0u;
        case 0x034: return VIRTIO_QUEUE_MAX;
        case 0x044: return d->vi[idx].queue_ready;
        case 0x060: return d->vi[idx].irq_status;
        case 0x070: return d->vi[idx].status;
        default: return 0;
        }
    }
    switch (off) {
    case 0x014: d->vi[idx].dev_feat_sel = (uint32_t)wdata; break;
    case 0x024: d->vi[idx].drv_feat_sel = (uint32_t)wdata; break;
    case 0x030: d->vi[idx].queue_sel = (uint32_t)wdata; break;
    case 0x038: d->vi[idx].queue_num = (uint32_t)wdata; break;
    case 0x044: d->vi[idx].queue_ready = (uint32_t)wdata & 1u; break;
    case 0x064: d->vi[idx].irq_status &= ~(uint32_t)wdata; break;
    case 0x070: d->vi[idx].status = (uint32_t)wdata; break;
    case 0x080: d->vi[idx].queue_desc  = (d->vi[idx].queue_desc  & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x084: d->vi[idx].queue_desc  = (d->vi[idx].queue_desc  & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    case 0x090: d->vi[idx].queue_avail = (d->vi[idx].queue_avail & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x094: d->vi[idx].queue_avail = (d->vi[idx].queue_avail & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    case 0x0A0: d->vi[idx].queue_used  = (d->vi[idx].queue_used  & 0xFFFFFFFF00000000ULL) | (uint32_t)wdata; break;
    case 0x0A4: d->vi[idx].queue_used  = (d->vi[idx].queue_used  & 0x00000000FFFFFFFFULL) | ((uint64_t)(uint32_t)wdata << 32); break;
    default: break;
    }
    return 0;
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
        uint64_t slot = (paddr - VIRTIO_BASE) / 0x200ULL;
        uint64_t off  = (paddr - VIRTIO_BASE) & 0x1FFULL;
        if (slot == 0 && d->blk_fp)
            return virtio_mmio_blk(e, d, off, size, is_write, wdata);
        if (slot == 1 && d->net_enabled)
            return virtio_mmio_net(e, d, off, size, is_write, wdata);
        if (slot == 2 && d->gui_enabled)
            return virtio_mmio_gpu(e, d, off, is_write, wdata);
        if ((slot == 3 || slot == 4) && d->gui_enabled)
            return virtio_mmio_input(d, (int)(slot - 3), off, is_write, wdata);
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
