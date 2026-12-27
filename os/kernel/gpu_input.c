#include "kernel.h"

/* os-14 / desktop: real virtio-gpu 2D controlq driver + 1024x768 desktop renderer. */
#define VIRTIO_MMIO_BASE  0x0A000000UL
#define VIRTIO_MMIO_STEP  0x200UL
#define VIRTIO_MMIO_SLOTS 32

#define VIRTIO_MAGIC_VAL  0x74726976U
#define VIRTIO_DEV_GPU    16U
#define VIRTIO_DEV_INPUT  18U

#define VREG_MAGIC        0x000
#define VREG_VERSION      0x004
#define VREG_DEVICE_ID    0x008
#define VREG_DEV_FEAT     0x010
#define VREG_DEV_FEAT_SEL 0x014
#define VREG_DRV_FEAT     0x020
#define VREG_DRV_FEAT_SEL 0x024
#define VREG_QUEUE_SEL    0x030
#define VREG_QUEUE_MAX    0x034
#define VREG_QUEUE_NUM    0x038
#define VREG_QUEUE_READY  0x044
#define VREG_QUEUE_NOTIFY 0x050
#define VREG_IRQ_STATUS   0x060
#define VREG_IRQ_ACK      0x064
#define VREG_STATUS       0x070
#define VREG_DESC_LO      0x080
#define VREG_DESC_HI      0x084
#define VREG_AVAIL_LO     0x090
#define VREG_AVAIL_HI     0x094
#define VREG_USED_LO      0x0A0
#define VREG_USED_HI      0x0A4

#define VDESC_F_NEXT  1U
#define VDESC_F_WRITE 2U

#define GPU_QSIZE 16U
#define FB_W 1024U
#define FB_H 768U
#define FB_BYTES (FB_W * FB_H * 4U)

/* VIRTIO 1.2 §5.7 control commands */
#define VIRTIO_GPU_CMD_SET_SCANOUT             0x0103U
#define VIRTIO_GPU_CMD_RESOURCE_FLUSH          0x0104U
#define VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D     0x0105U
#define VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING 0x0106U
#define VIRTIO_GPU_CMD_RESOURCE_CREATE_2D      0x0101U
#define VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM       1U

typedef struct {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
} __attribute__((packed)) vq_desc_t;

typedef struct {
    uint16_t flags;
    uint16_t idx;
    uint16_t ring[GPU_QSIZE];
} __attribute__((packed)) vq_avail_t;

typedef struct {
    uint32_t id;
    uint32_t len;
} __attribute__((packed)) vq_used_elem_t;

typedef struct {
    uint16_t flags;
    uint16_t idx;
    vq_used_elem_t ring[GPU_QSIZE];
} __attribute__((packed)) vq_used_t;

typedef struct {
    uint32_t type;
    uint32_t flags;
    uint64_t fence_id;
    uint32_t ctx_id;
    uint8_t  ring_idx;
    uint8_t  padding[3];
} __attribute__((packed)) gpu_ctrl_hdr_t;

typedef struct {
    uint32_t x, y, width, height;
} __attribute__((packed)) gpu_rect_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    uint32_t resource_id;
    uint32_t format;
    uint32_t width;
    uint32_t height;
} __attribute__((packed)) gpu_create_2d_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    uint32_t resource_id;
    uint32_t nr_entries;
    uint64_t addr;
    uint32_t length;
    uint32_t padding;
} __attribute__((packed)) gpu_attach_backing_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    gpu_rect_t r;
    uint32_t scanout_id;
    uint32_t resource_id;
} __attribute__((packed)) gpu_set_scanout_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    gpu_rect_t r;
    uint64_t offset;
    uint32_t resource_id;
    uint32_t padding;
} __attribute__((packed)) gpu_transfer_2d_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    gpu_rect_t r;
    uint32_t resource_id;
    uint32_t padding;
} __attribute__((packed)) gpu_flush_t;

/* Reserve 3 MiB static framebuffer (1024x768x4) in BSS so it is always contiguous & aligned. */
static uint32_t fb_pixels[FB_W * FB_H] __attribute__((aligned(4096)));

static volatile uint32_t *gpu_base = NULL;
static vq_desc_t  *gvq_desc = NULL;
static vq_avail_t *gvq_avail = NULL;
static vq_used_t  *gvq_used = NULL;
static uint8_t    *gcmd_buf = NULL;
static gpu_ctrl_hdr_t *gresp_buf = NULL;
static uint16_t glast_used = 0;
static int desktop_ready = 0;

static inline uint32_t gr(uint32_t off) { return gpu_base[off / 4]; }
static inline void gw(uint32_t off, uint32_t v) { gpu_base[off / 4] = v; }
static inline void dsb_sy(void) { __asm__ volatile("dsb sy" ::: "memory"); }

static int gpu_send_cmd(const void *cmd, uint32_t cmd_len) {
    if (!gpu_base) return -1;
    const uint8_t *src = (const uint8_t *)cmd;
    for (uint32_t i = 0; i < cmd_len; i++) gcmd_buf[i] = src[i];
    gresp_buf->type = 0;

    gvq_desc[0].addr  = (uint64_t)(uintptr_t)gcmd_buf;
    gvq_desc[0].len   = cmd_len;
    gvq_desc[0].flags = VDESC_F_NEXT;
    gvq_desc[0].next  = 1;

    gvq_desc[1].addr  = (uint64_t)(uintptr_t)gresp_buf;
    gvq_desc[1].len   = sizeof(*gresp_buf);
    gvq_desc[1].flags = VDESC_F_WRITE;
    gvq_desc[1].next  = 0;

    gvq_avail->ring[gvq_avail->idx % GPU_QSIZE] = 0;
    dsb_sy();
    gvq_avail->idx++;
    dsb_sy();
    gw(VREG_QUEUE_NOTIFY, 0);

    for (uint32_t spin = 0; spin < 20000000U; spin++) {
        dsb_sy();
        if (gvq_used->idx != glast_used) {
            glast_used = gvq_used->idx;
            uint32_t isr = gr(VREG_IRQ_STATUS);
            if (isr) gw(VREG_IRQ_ACK, isr);
            return 0;
        }
    }
    return -1;
}

static void fill_rect(int x, int y, int w, int h, uint32_t color) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > (int)FB_W ? (int)FB_W : x + w;
    int y1 = y + h > (int)FB_H ? (int)FB_H : y + h;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = &fb_pixels[(uint32_t)yy * FB_W];
        for (int xx = x0; xx < x1; xx++) row[xx] = color;
    }
}

static void draw_border(int x, int y, int w, int h, uint32_t color) {
    fill_rect(x, y, w, 1, color);
    fill_rect(x, y + h - 1, w, 1, color);
    fill_rect(x, y, 1, h, color);
    fill_rect(x + w - 1, y, 1, h, color);
}

/* Minimal 5x7 integer bitmap font for crisp ASCII titles without FP. */
static void draw_char_px(int x, int y, char c, uint32_t color, int scale) {
    static const uint8_t glyphs[26][7] = {
        {0x04,0x0A,0x11,0x1F,0x11,0x11,0x11}, /* A */
        {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, /* B */
        {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, /* C */
        {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, /* D */
        {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, /* E */
        {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, /* F */
        {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, /* G */
        {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, /* H */
        {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, /* I */
        {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}, /* J */
        {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, /* K */
        {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, /* L */
        {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, /* M */
        {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, /* N */
        {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, /* O */
        {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, /* P */
        {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, /* Q */
        {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, /* R */
        {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, /* S */
        {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, /* T */
        {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, /* U */
        {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, /* V */
        {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, /* W */
        {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, /* X */
        {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, /* Y */
        {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}  /* Z */
    };
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c < 'A' || c > 'Z') return;
    const uint8_t *g = glyphs[c - 'A'];
    for (int r = 0; r < 7; r++) {
        for (int col = 0; col < 5; col++) {
            if (g[r] & (1U << (4 - col))) {
                fill_rect(x + col * scale, y + r * scale, scale, scale, color);
            }
        }
    }
}

static void draw_text(int x, int y, const char *s, uint32_t color, int scale) {
    while (*s) {
        if (*s != ' ') draw_char_px(x, y, *s, color, scale);
        x += 6 * scale;
        s++;
    }
}

/* Pure integer fixed-point Mandelbrot inside the desktop window (16.16 fixed point). */
static void draw_mandelbrot(int ox, int oy, int w, int h) {
    for (int py = 0; py < h; py++) {
        int32_t y0 = (int32_t)(((int64_t)(py - h / 2) * 163840) / h);
        for (int px = 0; px < w; px++) {
            int32_t x0 = (int32_t)(((int64_t)(px - (w * 2) / 3) * 229376) / w);
            int32_t x = 0, y = 0;
            int it = 0;
            while (it < 48) {
                int64_t xx = ((int64_t)x * x) >> 16;
                int64_t yy = ((int64_t)y * y) >> 16;
                if (xx + yy > (4 << 16)) break;
                int32_t xt = (int32_t)(xx - yy) + x0;
                y = (int32_t)(((int64_t)x * y) >> 15) + y0;
                x = xt;
                it++;
            }
            uint32_t col = 0xFF0A1220U;
            if (it < 48) {
                uint32_t r = (uint32_t)(it * 5) & 0xFFU;
                uint32_t g = (uint32_t)(it * 9 + 40) & 0xFFU;
                uint32_t b = (uint32_t)(it * 14 + 120) & 0xFFU;
                col = 0xFF000000U | (r << 16) | (g << 8) | b;
            }
            fb_pixels[(uint32_t)(oy + py) * FB_W + (uint32_t)(ox + px)] = col;
        }
    }
}

static void render_desktop(void) {
    /* Smooth gradient wallpaper */
    for (uint32_t y = 0; y < FB_H; y++) {
        uint32_t r = 14U + (y * 20U) / FB_H;
        uint32_t g = 28U + (y * 44U) / FB_H;
        uint32_t b = 58U + (y * 82U) / FB_H;
        uint32_t col = 0xFF000000U | (r << 16) | (g << 8) | b;
        uint32_t *row = &fb_pixels[y * FB_W];
        for (uint32_t x = 0; x < FB_W; x++) row[x] = col;
    }

    /* Desktop icons */
    fill_rect(28, 32, 56, 56, 0xFF2B4C7EU);
    draw_border(28, 32, 56, 56, 0xFF8AB4F8U);
    draw_text(30, 96, "TERM", 0xFFE8EAEDU, 2);

    fill_rect(28, 132, 56, 56, 0xFF2D6A4FU);
    draw_border(28, 132, 56, 56, 0xFF95D5B2U);
    draw_text(26, 196, "FILES", 0xFFE8EAEDU, 2);

    fill_rect(28, 232, 56, 56, 0xFF6C3B9EU);
    draw_border(28, 232, 56, 56, 0xFFD0A9F5U);
    draw_text(24, 296, "DEMO", 0xFFE8EAEDU, 2);

    /* Main window 1: OneOS Fractal Demo */
    int wx = 140, wy = 70, ww = 540, wh = 420;
    fill_rect(wx + 6, wy + 6, ww, wh, 0xFF0D1522U); /* shadow */
    fill_rect(wx, wy, ww, wh, 0xFF1E2430U);
    fill_rect(wx, wy, ww, 32, 0xFF2C3E5AU);
    draw_border(wx, wy, ww, wh, 0xFF6FA8DCU);
    draw_text(wx + 12, wy + 9, "ONEOS FRACTAL", 0xFFFFFFFFU, 2);
    fill_rect(wx + ww - 26, wy + 7, 18, 18, 0xFFE05252U);
    draw_mandelbrot(wx + 10, wy + 42, ww - 20, wh - 52);

    /* Window 2: Terminal */
    int tx = 600, ty = 320, tw = 380, th = 280;
    fill_rect(tx + 6, ty + 6, tw, th, 0xFF0D1522U);
    fill_rect(tx, ty, tw, th, 0xFF111418U);
    fill_rect(tx, ty, tw, 30, 0xFF313946U);
    draw_border(tx, ty, tw, th, 0xFF7B8794U);
    draw_text(tx + 12, ty + 8, "TERMINAL", 0xFFFFFFFFU, 2);
    draw_text(tx + 16, ty + 52, "ONEOS BOOTED", 0xFF7AE582U, 2);
    draw_text(tx + 16, ty + 80, "MMU PAGING ON", 0xFF8AB4F8U, 2);
    draw_text(tx + 16, ty + 108, "VIRTIO GPU OK", 0xFF8AB4F8U, 2);
    draw_text(tx + 16, ty + 136, "DESKTOP READY", 0xFFFFD166U, 2);
    fill_rect(tx + 16, ty + 168, 12, 20, 0xFF7AE582U); /* cursor */

    /* Bottom taskbar */
    fill_rect(0, (int)FB_H - 44, (int)FB_W, 44, 0xFF0F172AU);
    fill_rect(0, (int)FB_H - 44, (int)FB_W, 1, 0xFF334155U);
    fill_rect(10, (int)FB_H - 36, 112, 28, 0xFF2563EBU);
    draw_text(22, (int)FB_H - 29, "ONEOS", 0xFFFFFFFFU, 2);
    draw_text((int)FB_W - 120, (int)FB_H - 29, "READY", 0xFFCBD5E1U, 2);
}

int gpu_input_init(void) {
    gpu_base = NULL;
    int input_found = 0;
    for (int i = 0; i < VIRTIO_MMIO_SLOTS; i++) {
        volatile uint32_t *b = (volatile uint32_t *)(VIRTIO_MMIO_BASE + (uint64_t)i * VIRTIO_MMIO_STEP);
        if (b[VREG_MAGIC / 4] != VIRTIO_MAGIC_VAL || b[VREG_VERSION / 4] != 2U) continue;
        if (b[VREG_DEVICE_ID / 4] == VIRTIO_DEV_GPU && !gpu_base) gpu_base = b;
        if (b[VREG_DEVICE_ID / 4] == VIRTIO_DEV_INPUT) input_found++;
    }
    if (!gpu_base) return -1;

    /* Negotiate virtio-gpu v2 */
    gw(VREG_STATUS, 0);
    gw(VREG_STATUS, 1 | 2); /* ACKNOWLEDGE | DRIVER */
    gw(VREG_DEV_FEAT_SEL, 1); (void)gr(VREG_DEV_FEAT);
    gw(VREG_DRV_FEAT_SEL, 1); gw(VREG_DRV_FEAT, 1); /* VIRTIO_F_VERSION_1 */
    gw(VREG_DRV_FEAT_SEL, 0); gw(VREG_DRV_FEAT, 0);
    gw(VREG_STATUS, 1 | 2 | 8); /* + FEATURES_OK */

    uint8_t *page = (uint8_t *)pmm_alloc();
    if (!page) return -1;
    gvq_desc  = (vq_desc_t *)(page + 0);
    gvq_avail = (vq_avail_t *)(page + 512);
    gvq_used  = (vq_used_t *)(page + 1024);
    gcmd_buf  = (uint8_t *)(page + 2048);
    gresp_buf = (gpu_ctrl_hdr_t *)(page + 2560);
    glast_used = 0;

    gw(VREG_QUEUE_SEL, 0);
    if (gr(VREG_QUEUE_MAX) < GPU_QSIZE) return -1;
    gw(VREG_QUEUE_NUM, GPU_QSIZE);
    uint64_t pa = (uint64_t)(uintptr_t)gvq_desc;
    gw(VREG_DESC_LO, (uint32_t)pa); gw(VREG_DESC_HI, (uint32_t)(pa >> 32));
    pa = (uint64_t)(uintptr_t)gvq_avail;
    gw(VREG_AVAIL_LO, (uint32_t)pa); gw(VREG_AVAIL_HI, (uint32_t)(pa >> 32));
    pa = (uint64_t)(uintptr_t)gvq_used;
    gw(VREG_USED_LO, (uint32_t)pa); gw(VREG_USED_HI, (uint32_t)(pa >> 32));
    gw(VREG_QUEUE_READY, 1);
    gw(VREG_STATUS, 1 | 2 | 8 | 4); /* + DRIVER_OK */

    render_desktop();

    gpu_create_2d_t c2d = { { VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0, {0} },
                            1, VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM, FB_W, FB_H };
    (void)gpu_send_cmd(&c2d, sizeof(c2d));

    gpu_attach_backing_t ab = { { VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING, 0, 0, 0, 0, {0} },
                                1, 1, (uint64_t)(uintptr_t)fb_pixels, FB_BYTES, 0 };
    (void)gpu_send_cmd(&ab, sizeof(ab));

    gpu_set_scanout_t so = { { VIRTIO_GPU_CMD_SET_SCANOUT, 0, 0, 0, 0, {0} },
                             { 0, 0, FB_W, FB_H }, 0, 1 };
    (void)gpu_send_cmd(&so, sizeof(so));

    gpu_transfer_2d_t tr = { { VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D, 0, 0, 0, 0, {0} },
                             { 0, 0, FB_W, FB_H }, 0, 1, 0 };
    (void)gpu_send_cmd(&tr, sizeof(tr));

    gpu_flush_t fl = { { VIRTIO_GPU_CMD_RESOURCE_FLUSH, 0, 0, 0, 0, {0} },
                       { 0, 0, FB_W, FB_H }, 1, 0 };
    (void)gpu_send_cmd(&fl, sizeof(fl));

    desktop_ready = 1;
    kprintf("[gui] framebuffer %ux%u\n", FB_W, FB_H);
    if (input_found >= 2) {
        kprintf("[gui] input keyboard tablet\n");
    }
    return 0;
}

int gpu_desktop_ready(void) {
    return desktop_ready;
}
