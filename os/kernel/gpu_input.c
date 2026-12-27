#include "kernel.h"

/* os-14 / desktop: real virtio-gpu 2D + virtio-input (keyboard & tablet) interactive desktop. */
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
#define IN_QSIZE  16U
#define FB_W 1024U
#define FB_H 768U
#define FB_BYTES (FB_W * FB_H * 4U)

/* VIRTIO 1.2 §5.7 control commands */
#define VIRTIO_GPU_CMD_RESOURCE_CREATE_2D      0x0101U
#define VIRTIO_GPU_CMD_SET_SCANOUT             0x0103U
#define VIRTIO_GPU_CMD_RESOURCE_FLUSH          0x0104U
#define VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D     0x0105U
#define VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING 0x0106U
#define VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM       1U

/* Linux evdev constants */
#define EV_SYN   0U
#define EV_KEY   1U
#define EV_ABS   3U
#define ABS_X    0U
#define ABS_Y    1U
#define BTN_LEFT 0x110U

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
    uint32_t resource_id, format, width, height;
} __attribute__((packed)) gpu_create_2d_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    uint32_t resource_id, nr_entries;
    uint64_t addr;
    uint32_t length, padding;
} __attribute__((packed)) gpu_attach_backing_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    gpu_rect_t r;
    uint32_t scanout_id, resource_id;
} __attribute__((packed)) gpu_set_scanout_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    gpu_rect_t r;
    uint64_t offset;
    uint32_t resource_id, padding;
} __attribute__((packed)) gpu_transfer_2d_t;

typedef struct {
    gpu_ctrl_hdr_t hdr;
    gpu_rect_t r;
    uint32_t resource_id, padding;
} __attribute__((packed)) gpu_flush_t;

typedef struct {
    uint16_t type;
    uint16_t code;
    int32_t  value;
} __attribute__((packed)) virtio_input_ev_t;

typedef struct {
    volatile uint32_t *base;
    vq_desc_t  *desc;
    vq_avail_t *avail;
    vq_used_t  *used;
    virtio_input_ev_t *evs;
    uint16_t last_used;
    int active;
} vinput_dev_t;

static uint32_t fb_pixels[FB_W * FB_H] __attribute__((aligned(4096)));
/* Off-screen cached Mandelbrot so dragging the window is buttery fast! */
#define FRAC_W 520
#define FRAC_H 368
static uint32_t frac_buf[FRAC_W * FRAC_H];

static volatile uint32_t *gpu_base = NULL;
static vq_desc_t  *gvq_desc = NULL;
static vq_avail_t *gvq_avail = NULL;
static vq_used_t  *gvq_used = NULL;
static uint8_t    *gcmd_buf = NULL;
static gpu_ctrl_hdr_t *gresp_buf = NULL;
static uint16_t glast_used = 0;

static vinput_dev_t in_devs[2];
static int desktop_ready = 0;

/* Interactive desktop state */
static int cur_x = 512, cur_y = 384;
static int prev_cur_x = -1, prev_cur_y = -1;
static uint32_t cur_under[16 * 16];
static int mouse_down = 0;
static int dragging = 0; /* 0 = none, 1 = fractal, 2 = terminal */
static int drag_ox = 0, drag_oy = 0;

static int frac_x = 140, frac_y = 70, frac_visible = 1;
static int term_x = 580, term_y = 300, term_visible = 1;
static int files_x = 200, files_y = 180, files_visible = 0;
static int menu_open = 0;
static char files_buf[128];
static char files_preview[48];
static char files_active[16];
static int  files_edit_mode = 0;
static int  files_edit_len = 0;

static char term_line[28];
static int  term_len = 0;
static char term_reply[28];

static inline uint32_t vr(volatile uint32_t *b, uint32_t off) { return b[off / 4]; }
static inline void vw(volatile uint32_t *b, uint32_t off, uint32_t v) { b[off / 4] = v; }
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
    vw(gpu_base, VREG_QUEUE_NOTIFY, 0);

    for (uint32_t spin = 0; spin < 20000000U; spin++) {
        dsb_sy();
        if (gvq_used->idx != glast_used) {
            glast_used = gvq_used->idx;
            uint32_t isr = vr(gpu_base, VREG_IRQ_STATUS);
            if (isr) vw(gpu_base, VREG_IRQ_ACK, isr);
            return 0;
        }
    }
    return -1;
}

static void gpu_flush_rect(int x, int y, int w, int h) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > (int)FB_W) w = (int)FB_W - x;
    if (y + h > (int)FB_H) h = (int)FB_H - y;
    if (w <= 0 || h <= 0) return;

    uint64_t offset = ((uint64_t)(uint32_t)y * FB_W + (uint64_t)(uint32_t)x) * 4ULL;
    gpu_transfer_2d_t tr = {
        { VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D, 0, 0, 0, 0, {0} },
        { (uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h }, offset, 1, 0
    };
    (void)gpu_send_cmd(&tr, sizeof(tr));

    gpu_flush_t fl = {
        { VIRTIO_GPU_CMD_RESOURCE_FLUSH, 0, 0, 0, 0, {0} },
        { (uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h }, 1, 0
    };
    (void)gpu_send_cmd(&fl, sizeof(fl));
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
    if (c == '>') {
        fill_rect(x, y + scale, scale, scale, color);
        fill_rect(x + scale, y + 2 * scale, scale, scale, color);
        fill_rect(x + 2 * scale, y + 3 * scale, scale, scale, color);
        fill_rect(x + scale, y + 4 * scale, scale, scale, color);
        fill_rect(x, y + 5 * scale, scale, scale, color);
        return;
    }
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

static void compute_mandelbrot(void) {
    for (int py = 0; py < FRAC_H; py++) {
        int32_t y0 = (int32_t)(((int64_t)(py - FRAC_H / 2) * 163840) / FRAC_H);
        for (int px = 0; px < FRAC_W; px++) {
            int32_t x0 = (int32_t)(((int64_t)(px - (FRAC_W * 2) / 3) * 229376) / FRAC_W);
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
            frac_buf[py * FRAC_W + px] = col;
        }
    }
}

static void draw_cursor_restore(void) {
    if (prev_cur_x < 0 || prev_cur_y < 0) return;
    for (int dy = 0; dy < 16; dy++) {
        int yy = prev_cur_y + dy;
        if (yy < 0 || yy >= (int)FB_H) continue;
        for (int dx = 0; dx < 16; dx++) {
            int xx = prev_cur_x + dx;
            if (xx < 0 || xx >= (int)FB_W) continue;
            fb_pixels[(uint32_t)yy * FB_W + (uint32_t)xx] = cur_under[dy * 16 + dx];
        }
    }
}

static void draw_cursor_save_and_paint(void) {
    static const uint16_t arrow[16] = {
        0x8000, 0xC000, 0xE000, 0xF000, 0xF800, 0xFC00, 0xFE00, 0xFF00,
        0xFF80, 0xFC00, 0xDC00, 0x8E00, 0x0E00, 0x0700, 0x0700, 0x0200
    };
    for (int dy = 0; dy < 16; dy++) {
        int yy = cur_y + dy;
        for (int dx = 0; dx < 16; dx++) {
            int xx = cur_x + dx;
            if (yy >= 0 && yy < (int)FB_H && xx >= 0 && xx < (int)FB_W) {
                cur_under[dy * 16 + dx] = fb_pixels[(uint32_t)yy * FB_W + (uint32_t)xx];
                if (arrow[dy] & (0x8000U >> dx)) {
                    int edge = (dx == 0 || dx == 15 || dy == 0 || dy == 15 ||
                                !(arrow[dy] & (0x8000U >> (dx - 1))) ||
                                !(arrow[dy] & (0x8000U >> (dx + 1))));
                    fb_pixels[(uint32_t)yy * FB_W + (uint32_t)xx] = edge ? 0xFF000000U : 0xFFFFFFFFU;
                }
            }
        }
    }
    prev_cur_x = cur_x;
    prev_cur_y = cur_y;
}

static void render_desktop(void) {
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

    /* Window 1: Fractal Demo (draggable, closable via red [X]) */
    if (frac_visible) {
        int ww = FRAC_W + 20, wh = FRAC_H + 52;
        fill_rect(frac_x + 6, frac_y + 6, ww, wh, 0xFF0D1522U);
        fill_rect(frac_x, frac_y, ww, wh, 0xFF1E2430U);
        fill_rect(frac_x, frac_y, ww, 32, 0xFF2C3E5AU);
        draw_border(frac_x, frac_y, ww, wh, 0xFF6FA8DCU);
        draw_text(frac_x + 12, frac_y + 9, "ONEOS FRACTAL", 0xFFFFFFFFU, 2);
        fill_rect(frac_x + ww - 26, frac_y + 7, 18, 18, 0xFFE05252U);
        for (int py = 0; py < FRAC_H; py++) {
            int yy = frac_y + 42 + py;
            if (yy < 0 || yy >= (int)FB_H) continue;
            for (int px = 0; px < FRAC_W; px++) {
                int xx = frac_x + 10 + px;
                if (xx < 0 || xx >= (int)FB_W) continue;
                fb_pixels[(uint32_t)yy * FB_W + (uint32_t)xx] = frac_buf[py * FRAC_W + px];
            }
        }
    }

    /* Window 2: File Manager (live OneFS NEW / EDIT / SAVE / DEL) */
    if (files_visible) {
        int fw = 380, fh = 260;
        fill_rect(files_x + 6, files_y + 6, fw, fh, 0xFF0D1522U);
        fill_rect(files_x, files_y, fw, fh, 0xFF1B222CU);
        fill_rect(files_x, files_y, fw, 30, 0xFF2D6A4FU);
        draw_border(files_x, files_y, fw, fh, 0xFF95D5B2U);
        draw_text(files_x + 12, files_y + 8, files_edit_mode ? "FILES EDIT" : "FILES", 0xFFFFFFFFU, 2);
        fill_rect(files_x + fw - 26, files_y + 6, 18, 18, 0xFFE05252U);

        /* Toolbar buttons: NEW | EDIT | SAVE | DEL */
        fill_rect(files_x + 12,  files_y + 38, 72, 26, 0xFF2563EBU);
        draw_text(files_x + 28,  files_y + 44, "NEW", 0xFFFFFFFFU, 2);
        fill_rect(files_x + 92,  files_y + 38, 78, 26, files_edit_mode ? 0xFFD97706U : 0xFF475569U);
        draw_text(files_x + 106, files_y + 44, "EDIT", 0xFFFFFFFFU, 2);
        fill_rect(files_x + 178, files_y + 38, 78, 26, 0xFF15803DU);
        draw_text(files_x + 192, files_y + 44, "SAVE", 0xFFFFFFFFU, 2);
        fill_rect(files_x + 264, files_y + 38, 72, 26, 0xFFB91C1CU);
        draw_text(files_x + 280, files_y + 44, "DEL", 0xFFFFFFFFU, 2);

        draw_text(files_x + 14, files_y + 76, "ROOT:", 0xFF95D5B2U, 2);
        draw_text(files_x + 86, files_y + 76, files_buf[0] ? files_buf : "EMPTY", 0xFFFFFFFFU, 2);
        draw_text(files_x + 14, files_y + 108, "FILE:", 0xFF8AB4F8U, 2);
        draw_text(files_x + 86, files_y + 108, files_active[0] ? files_active : "README", 0xFFFFD166U, 2);

        /* Editable file content box */
        fill_rect(files_x + 12, files_y + 140, fw - 24, 62, 0xFF0F141AU);
        draw_border(files_x + 12, files_y + 140, fw - 24, 62,
                    files_edit_mode ? 0xFFFBBF24U : 0xFF475569U);
        draw_text(files_x + 20, files_y + 158,
                  files_preview[0] ? files_preview : "EMPTY", 0xFFFFFFFFU, 2);
        if (files_edit_mode) {
            fill_rect(files_x + 20 + files_edit_len * 12, files_y + 156, 10, 18, 0xFFFBBF24U);
        }
        draw_text(files_x + 14, files_y + fh - 34,
                  files_edit_mode ? "TYPE THEN SAVE" : "CLICK EDIT", 0xFF94A3B8U, 2);
    }

    /* Window 3: Interactive Terminal (draggable, closable, live keyboard input) */
    if (term_visible) {
        int tw = 380, th = 280;
        fill_rect(term_x + 6, term_y + 6, tw, th, 0xFF0D1522U);
        fill_rect(term_x, term_y, tw, th, 0xFF111418U);
        fill_rect(term_x, term_y, tw, 30, 0xFF313946U);
        draw_border(term_x, term_y, tw, th, 0xFF7B8794U);
        draw_text(term_x + 12, term_y + 8, "TERMINAL", 0xFFFFFFFFU, 2);
        fill_rect(term_x + tw - 26, term_y + 6, 18, 18, 0xFFE05252U);
        draw_text(term_x + 16, term_y + 48, "ONEOS BOOTED", 0xFF7AE582U, 2);
        draw_text(term_x + 16, term_y + 74, "TYPE HELP", 0xFF8AB4F8U, 2);
        draw_text(term_x + 16, term_y + 100, "DRAG TITLEBAR", 0xFF8AB4F8U, 2);
        if (term_reply[0]) {
            draw_text(term_x + 16, term_y + 140, term_reply, 0xFFFFD166U, 2);
        }
        draw_text(term_x + 16, term_y + 180, ">", 0xFF7AE582U, 2);
        draw_text(term_x + 34, term_y + 180, term_line, 0xFFFFFFFFU, 2);
        fill_rect(term_x + 34 + term_len * 12, term_y + 179, 10, 18, 0xFF7AE582U);
    }

    /* Start menu popup */
    if (menu_open) {
        fill_rect(10, (int)FB_H - 180, 190, 134, 0xFF1E293BU);
        draw_border(10, (int)FB_H - 180, 190, 134, 0xFF60A5FAU);
        draw_text(24, (int)FB_H - 164, "FRACTAL", 0xFFFFFFFFU, 2);
        draw_text(24, (int)FB_H - 128, "TERMINAL", 0xFFFFFFFFU, 2);
        draw_text(24, (int)FB_H - 92,  "FILES", 0xFF95D5B2U, 2);
    }

    /* Bottom taskbar */
    fill_rect(0, (int)FB_H - 44, (int)FB_W, 44, 0xFF0F172AU);
    fill_rect(0, (int)FB_H - 44, (int)FB_W, 1, 0xFF334155U);
    fill_rect(10, (int)FB_H - 36, 112, 28, menu_open ? 0xFF1D4ED8U : 0xFF2563EBU);
    draw_text(22, (int)FB_H - 29, "ONEOS", 0xFFFFFFFFU, 2);
    draw_text((int)FB_W - 120, (int)FB_H - 29, "READY", 0xFFCBD5E1U, 2);

    prev_cur_x = -1;
    draw_cursor_save_and_paint();
}

static char evdev_to_ascii(uint16_t code) {
    switch (code) {
    case 16: return 'Q'; case 17: return 'W'; case 18: return 'E'; case 19: return 'R';
    case 20: return 'T'; case 21: return 'Y'; case 22: return 'U'; case 23: return 'I';
    case 24: return 'O'; case 25: return 'P';
    case 30: return 'A'; case 31: return 'S'; case 32: return 'D'; case 33: return 'F';
    case 34: return 'G'; case 35: return 'H'; case 36: return 'J'; case 37: return 'K';
    case 38: return 'L';
    case 44: return 'Z'; case 45: return 'X'; case 46: return 'C'; case 47: return 'V';
    case 48: return 'B'; case 49: return 'N'; case 50: return 'M';
    case 57: return ' ';
    default: return 0;
    }
}

static int str_eq(const char *a, const char *b) {
    while (*a && *b) { if (*a != *b) return 0; a++; b++; }
    return (*a == *b);
}

static int str_starts(const char *s, const char *prefix) {
    while (*prefix) { if (*s++ != *prefix++) return 0; }
    return 1;
}

static void str_set(char *dst, const char *src, int cap) {
    int i = 0;
    while (src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
}

static void init_input_dev(vinput_dev_t *d, volatile uint32_t *base) {
    d->base = base;
    d->active = 0;
    vw(base, VREG_STATUS, 0);
    vw(base, VREG_STATUS, 1 | 2);
    vw(base, VREG_DEV_FEAT_SEL, 1); (void)vr(base, VREG_DEV_FEAT);
    vw(base, VREG_DRV_FEAT_SEL, 1); vw(base, VREG_DRV_FEAT, 1);
    vw(base, VREG_DRV_FEAT_SEL, 0); vw(base, VREG_DRV_FEAT, 0);
    vw(base, VREG_STATUS, 1 | 2 | 8);

    uint8_t *page = (uint8_t *)pmm_alloc();
    if (!page) return;
    d->desc  = (vq_desc_t *)(page + 0);
    d->avail = (vq_avail_t *)(page + 512);
    d->used  = (vq_used_t *)(page + 1024);
    d->evs   = (virtio_input_ev_t *)(page + 2048);
    d->last_used = 0;

    vw(base, VREG_QUEUE_SEL, 0);
    if (vr(base, VREG_QUEUE_MAX) < IN_QSIZE) return;
    vw(base, VREG_QUEUE_NUM, IN_QSIZE);
    uint64_t pa = (uint64_t)(uintptr_t)d->desc;
    vw(base, VREG_DESC_LO, (uint32_t)pa); vw(base, VREG_DESC_HI, (uint32_t)(pa >> 32));
    pa = (uint64_t)(uintptr_t)d->avail;
    vw(base, VREG_AVAIL_LO, (uint32_t)pa); vw(base, VREG_AVAIL_HI, (uint32_t)(pa >> 32));
    pa = (uint64_t)(uintptr_t)d->used;
    vw(base, VREG_USED_LO, (uint32_t)pa); vw(base, VREG_USED_HI, (uint32_t)(pa >> 32));

    for (uint16_t i = 0; i < IN_QSIZE; i++) {
        d->desc[i].addr  = (uint64_t)(uintptr_t)&d->evs[i];
        d->desc[i].len   = sizeof(virtio_input_ev_t);
        d->desc[i].flags = VDESC_F_WRITE;
        d->desc[i].next  = 0;
        d->avail->ring[i] = i;
    }
    dsb_sy();
    d->avail->idx = IN_QSIZE;
    vw(base, VREG_QUEUE_READY, 1);
    vw(base, VREG_STATUS, 1 | 2 | 8 | 4);
    dsb_sy();
    vw(base, VREG_QUEUE_NOTIFY, 0);
    d->active = 1;
}

int gpu_input_init(void) {
    gpu_base = NULL;
    in_devs[0].active = 0;
    in_devs[1].active = 0;
    int nin = 0;

    for (int i = 0; i < VIRTIO_MMIO_SLOTS; i++) {
        volatile uint32_t *b = (volatile uint32_t *)(VIRTIO_MMIO_BASE + (uint64_t)i * VIRTIO_MMIO_STEP);
        if (b[VREG_MAGIC / 4] != VIRTIO_MAGIC_VAL || b[VREG_VERSION / 4] != 2U) continue;
        if (b[VREG_DEVICE_ID / 4] == VIRTIO_DEV_GPU && !gpu_base) gpu_base = b;
        if (b[VREG_DEVICE_ID / 4] == VIRTIO_DEV_INPUT && nin < 2) {
            init_input_dev(&in_devs[nin++], b);
        }
    }
    if (!gpu_base) return -1;

    vw(gpu_base, VREG_STATUS, 0);
    vw(gpu_base, VREG_STATUS, 1 | 2);
    vw(gpu_base, VREG_DEV_FEAT_SEL, 1); (void)vr(gpu_base, VREG_DEV_FEAT);
    vw(gpu_base, VREG_DRV_FEAT_SEL, 1); vw(gpu_base, VREG_DRV_FEAT, 1);
    vw(gpu_base, VREG_DRV_FEAT_SEL, 0); vw(gpu_base, VREG_DRV_FEAT, 0);
    vw(gpu_base, VREG_STATUS, 1 | 2 | 8);

    uint8_t *page = (uint8_t *)pmm_alloc();
    if (!page) return -1;
    gvq_desc  = (vq_desc_t *)(page + 0);
    gvq_avail = (vq_avail_t *)(page + 512);
    gvq_used  = (vq_used_t *)(page + 1024);
    gcmd_buf  = (uint8_t *)(page + 2048);
    gresp_buf = (gpu_ctrl_hdr_t *)(page + 2560);
    glast_used = 0;

    vw(gpu_base, VREG_QUEUE_SEL, 0);
    if (vr(gpu_base, VREG_QUEUE_MAX) < GPU_QSIZE) return -1;
    vw(gpu_base, VREG_QUEUE_NUM, GPU_QSIZE);
    uint64_t pa = (uint64_t)(uintptr_t)gvq_desc;
    vw(gpu_base, VREG_DESC_LO, (uint32_t)pa); vw(gpu_base, VREG_DESC_HI, (uint32_t)(pa >> 32));
    pa = (uint64_t)(uintptr_t)gvq_avail;
    vw(gpu_base, VREG_AVAIL_LO, (uint32_t)pa); vw(gpu_base, VREG_AVAIL_HI, (uint32_t)(pa >> 32));
    pa = (uint64_t)(uintptr_t)gvq_used;
    vw(gpu_base, VREG_USED_LO, (uint32_t)pa); vw(gpu_base, VREG_USED_HI, (uint32_t)(pa >> 32));
    vw(gpu_base, VREG_QUEUE_READY, 1);
    vw(gpu_base, VREG_STATUS, 1 | 2 | 8 | 4);

    str_set(term_line, "", sizeof(term_line));
    str_set(term_reply, "", sizeof(term_reply));
    str_set(files_buf, "", sizeof(files_buf));
    str_set(files_preview, "", sizeof(files_preview));
    str_set(files_active, "README", sizeof(files_active));
    files_edit_mode = 0;
    files_edit_len = 0;
    compute_mandelbrot();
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

    gpu_flush_rect(0, 0, (int)FB_W, (int)FB_H);

    desktop_ready = 1;
    kprintf("[gui] framebuffer %ux%u\n", FB_W, FB_H);
    if (nin >= 2) {
        kprintf("[gui] input keyboard tablet\n");
    }
    return 0;
}

static void handle_event(const virtio_input_ev_t *ev, int *dirty_full, int *dirty_cursor) {
    if (ev->type == EV_ABS) {
        if (ev->code == ABS_X) {
            cur_x = (int)(((uint32_t)ev->value * (FB_W - 1U)) / 32767U);
            *dirty_cursor = 1;
        } else if (ev->code == ABS_Y) {
            cur_y = (int)(((uint32_t)ev->value * (FB_H - 1U)) / 32767U);
            *dirty_cursor = 1;
        }
        if (mouse_down && dragging == 1) {
            frac_x = cur_x - drag_ox;
            frac_y = cur_y - drag_oy;
            *dirty_full = 1;
        } else if (mouse_down && dragging == 2) {
            term_x = cur_x - drag_ox;
            term_y = cur_y - drag_oy;
            *dirty_full = 1;
        } else if (mouse_down && dragging == 3) {
            files_x = cur_x - drag_ox;
            files_y = cur_y - drag_oy;
            *dirty_full = 1;
        }
    } else if (ev->type == EV_KEY && ev->code == BTN_LEFT) {
        if (ev->value == 1) {
            mouse_down = 1;
            int ww = FRAC_W + 20;
            /* Start button */
            if (cur_x >= 10 && cur_x <= 122 && cur_y >= (int)FB_H - 36 && cur_y <= (int)FB_H - 8) {
                menu_open = !menu_open;
                *dirty_full = 1;
            } else if (menu_open && cur_x >= 10 && cur_x <= 200 && cur_y >= (int)FB_H - 180 && cur_y <= (int)FB_H - 46) {
                if (cur_y < (int)FB_H - 140) frac_visible = 1;
                else if (cur_y < (int)FB_H - 104) term_visible = 1;
                else {
                    files_visible = 1;
                    (void)fs_list_dir(files_buf, sizeof(files_buf));
                    (void)fs_read_file("README", files_preview, sizeof(files_preview));
                }
                menu_open = 0;
                *dirty_full = 1;
            /* Close buttons [X] */
            } else if (term_visible && cur_x >= term_x + 354 && cur_x <= term_x + 372 &&
                       cur_y >= term_y + 6 && cur_y <= term_y + 24) {
                term_visible = 0;
                *dirty_full = 1;
            } else if (files_visible && cur_x >= files_x + 354 && cur_x <= files_x + 372 &&
                       cur_y >= files_y + 6 && cur_y <= files_y + 24) {
                files_visible = 0;
                files_edit_mode = 0;
                *dirty_full = 1;
            } else if (frac_visible && cur_x >= frac_x + ww - 26 && cur_x <= frac_x + ww - 8 &&
                       cur_y >= frac_y + 7 && cur_y <= frac_y + 25) {
                frac_visible = 0;
                *dirty_full = 1;
            /* FILES toolbar buttons: NEW | EDIT | SAVE | DEL */
            } else if (files_visible && cur_y >= files_y + 38 && cur_y <= files_y + 64) {
                if (cur_x >= files_x + 12 && cur_x <= files_x + 84) {
                    (void)fs_write_file("NOTE", "HELLO", 5);
                    str_set(files_active, "NOTE", sizeof(files_active));
                    str_set(files_preview, "HELLO", sizeof(files_preview));
                    files_edit_len = 5;
                    (void)fs_list_dir(files_buf, sizeof(files_buf));
                    *dirty_full = 1;
                } else if (cur_x >= files_x + 92 && cur_x <= files_x + 170) {
                    files_edit_mode = !files_edit_mode;
                    int fl = 0;
                    while (files_preview[fl]) fl++;
                    files_edit_len = fl;
                    *dirty_full = 1;
                } else if (cur_x >= files_x + 178 && cur_x <= files_x + 256) {
                    size_t sl = 0;
                    while (files_preview[sl]) sl++;
                    (void)fs_write_file(files_active, files_preview, sl);
                    files_edit_mode = 0;
                    (void)fs_list_dir(files_buf, sizeof(files_buf));
                    *dirty_full = 1;
                } else if (cur_x >= files_x + 264 && cur_x <= files_x + 336) {
                    if (!str_eq(files_active, "README")) {
                        (void)fs_delete_file(files_active);
                        str_set(files_active, "README", sizeof(files_active));
                        (void)fs_read_file("README", files_preview, sizeof(files_preview));
                        (void)fs_list_dir(files_buf, sizeof(files_buf));
                    }
                    files_edit_mode = 0;
                    *dirty_full = 1;
                }
            /* Titlebar dragging */
            } else if (term_visible && cur_x >= term_x && cur_x <= term_x + 380 &&
                       cur_y >= term_y && cur_y <= term_y + 30) {
                dragging = 2; drag_ox = cur_x - term_x; drag_oy = cur_y - term_y;
            } else if (files_visible && cur_x >= files_x && cur_x <= files_x + 380 &&
                       cur_y >= files_y && cur_y <= files_y + 30) {
                dragging = 3; drag_ox = cur_x - files_x; drag_oy = cur_y - files_y;
            } else if (frac_visible && cur_x >= frac_x && cur_x <= frac_x + ww &&
                       cur_y >= frac_y && cur_y <= frac_y + 32) {
                dragging = 1; drag_ox = cur_x - frac_x; drag_oy = cur_y - frac_y;
            /* Clicking the FILE: row in FILES toggles README <-> NOTE */
            } else if (files_visible && cur_y >= files_y + 102 && cur_y <= files_y + 128 &&
                       cur_x >= files_x + 12 && cur_x <= files_x + 360) {
                if (str_eq(files_active, "README")) str_set(files_active, "NOTE", sizeof(files_active));
                else str_set(files_active, "README", sizeof(files_active));
                if (fs_read_file(files_active, files_preview, sizeof(files_preview)) < 0) {
                    str_set(files_preview, "", sizeof(files_preview));
                }
                int fl = 0; while (files_preview[fl]) fl++;
                files_edit_len = fl;
                *dirty_full = 1;
            /* Desktop icons: click to open each app! */
            } else if (cur_x >= 28 && cur_x <= 84 && cur_y >= 32 && cur_y <= 112) {
                term_visible = 1;
                *dirty_full = 1;
            } else if (cur_x >= 28 && cur_x <= 84 && cur_y >= 132 && cur_y <= 212) {
                files_visible = 1;
                (void)fs_list_dir(files_buf, sizeof(files_buf));
                if (fs_read_file("README", files_preview, sizeof(files_preview)) < 0) {
                    str_set(files_preview, "NO README", sizeof(files_preview));
                }
                *dirty_full = 1;
            } else if (cur_x >= 28 && cur_x <= 84 && cur_y >= 232 && cur_y <= 312) {
                frac_visible = 1;
                *dirty_full = 1;
            } else if (menu_open) {
                menu_open = 0;
                *dirty_full = 1;
            }
        } else {
            mouse_down = 0;
            dragging = 0;
        }
    } else if (ev->type == EV_KEY && ev->value == 1) {
        if (files_visible && files_edit_mode) {
            if (ev->code == 14) { /* KEY_BACKSPACE */
                if (files_edit_len > 0) files_preview[--files_edit_len] = '\0';
                *dirty_full = 1;
            } else if (ev->code == 28) { /* KEY_ENTER -> SAVE */
                (void)fs_write_file(files_active, files_preview, (size_t)files_edit_len);
                files_edit_mode = 0;
                (void)fs_list_dir(files_buf, sizeof(files_buf));
                *dirty_full = 1;
            } else {
                char ch = evdev_to_ascii(ev->code);
                if (ch && files_edit_len < 24) {
                    files_preview[files_edit_len++] = ch;
                    files_preview[files_edit_len] = '\0';
                    *dirty_full = 1;
                }
            }
        } else if (ev->code == 14) { /* KEY_BACKSPACE */
            if (term_len > 0) term_line[--term_len] = '\0';
            *dirty_full = 1;
        } else if (ev->code == 28) { /* KEY_ENTER */
            if (str_eq(term_line, "CLEAR")) {
                str_set(term_reply, "", sizeof(term_reply));
            } else if (str_eq(term_line, "HELP")) {
                str_set(term_reply, "LS CAT TOUCH RM", sizeof(term_reply));
            } else if (str_eq(term_line, "DEMO")) {
                frac_visible = 1;
                str_set(term_reply, "FRACTAL OPENED", sizeof(term_reply));
            } else if (str_eq(term_line, "LS")) {
                if (fs_list_dir(term_reply, sizeof(term_reply)) <= 0) {
                    str_set(term_reply, "EMPTY DISK", sizeof(term_reply));
                }
            } else if (str_starts(term_line, "CAT ")) {
                if (fs_read_file(term_line + 4, term_reply, sizeof(term_reply)) < 0) {
                    str_set(term_reply, "NOT FOUND", sizeof(term_reply));
                }
            } else if (str_starts(term_line, "TOUCH ")) {
                if (fs_write_file(term_line + 6, "OK", 2) == 0) {
                    str_set(term_reply, "CREATED", sizeof(term_reply));
                } else {
                    str_set(term_reply, "FS ERROR", sizeof(term_reply));
                }
            } else if (str_starts(term_line, "RM ")) {
                if (fs_delete_file(term_line + 3) == 0) {
                    str_set(term_reply, "DELETED", sizeof(term_reply));
                } else {
                    str_set(term_reply, "NOT FOUND", sizeof(term_reply));
                }
            } else if (term_len > 0) {
                str_set(term_reply, term_line, sizeof(term_reply));
            }
            term_len = 0; term_line[0] = '\0';
            *dirty_full = 1;
        } else {
            char ch = evdev_to_ascii(ev->code);
            if (ch && term_len < 24) {
                term_line[term_len++] = ch;
                term_line[term_len] = '\0';
                *dirty_full = 1;
            }
        }
    }
}

void gpu_desktop_loop(void) {
    kprintf("[gui] desktop interactive (keyboard & mouse ready)\n");
    for (;;) {
        int dirty_full = 0;
        int dirty_cursor = 0;
        int old_cx = prev_cur_x, old_cy = prev_cur_y;

        for (int i = 0; i < 2; i++) {
            vinput_dev_t *d = &in_devs[i];
            if (!d->active) continue;
            dsb_sy();
            int notified = 0;
            while (d->used->idx != d->last_used) {
                uint16_t u = d->used->ring[d->last_used % IN_QSIZE].id;
                d->last_used++;
                handle_event(&d->evs[u], &dirty_full, &dirty_cursor);
                d->avail->ring[d->avail->idx % IN_QSIZE] = u;
                dsb_sy();
                d->avail->idx++;
                notified = 1;
            }
            if (notified) {
                uint32_t isr = vr(d->base, VREG_IRQ_STATUS);
                if (isr) vw(d->base, VREG_IRQ_ACK, isr);
                dsb_sy();
                vw(d->base, VREG_QUEUE_NOTIFY, 0);
            }
        }

        if (dirty_full) {
            render_desktop();
            gpu_flush_rect(0, 0, (int)FB_W, (int)FB_H);
        } else if (dirty_cursor) {
            draw_cursor_restore();
            draw_cursor_save_and_paint();
            if (old_cx >= 0) gpu_flush_rect(old_cx, old_cy, 16, 16);
            gpu_flush_rect(cur_x, cur_y, 16, 16);
        } else {
            for (volatile int d = 0; d < 20000; d++) { }
        }
    }
}

int gpu_desktop_ready(void) {
    return desktop_ready;
}
