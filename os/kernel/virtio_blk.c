#include "kernel.h"

#define VIRTIO_MMIO_BASE  0x0A000000UL
#define VIRTIO_MMIO_STEP  0x200UL
#define VIRTIO_MMIO_SLOTS 32

#define VIRTIO_MAGIC_VAL  0x74726976U
#define VIRTIO_DEV_BLK    2U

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

#define QSIZE 8U

typedef struct {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
} __attribute__((packed)) vq_desc_t;

typedef struct {
    uint16_t flags;
    uint16_t idx;
    uint16_t ring[QSIZE];
} __attribute__((packed)) vq_avail_t;

typedef struct {
    uint32_t id;
    uint32_t len;
} __attribute__((packed)) vq_used_elem_t;

typedef struct {
    uint16_t flags;
    uint16_t idx;
    vq_used_elem_t ring[QSIZE];
} __attribute__((packed)) vq_used_t;

typedef struct {
    uint32_t type;
    uint32_t reserved;
    uint64_t sector;
} __attribute__((packed)) virtio_blk_hdr_t;

static volatile uint32_t *blk_base = NULL;
static vq_desc_t  *vq_desc = NULL;
static vq_avail_t *vq_avail = NULL;
static vq_used_t  *vq_used = NULL;
static virtio_blk_hdr_t *req_hdr = NULL;
static uint8_t *req_status = NULL;
static uint16_t last_used = 0;

static inline uint32_t vr(uint32_t off) { return blk_base[off / 4]; }
static inline void vw(uint32_t off, uint32_t v) { blk_base[off / 4] = v; }

static inline void dmb_sy(void) {
    __asm__ volatile("dsb sy" ::: "memory");
}

int virtio_blk_init(void) {
    blk_base = NULL;
    for (int i = 0; i < VIRTIO_MMIO_SLOTS; i++) {
        volatile uint32_t *b = (volatile uint32_t *)(VIRTIO_MMIO_BASE + (uint64_t)i * VIRTIO_MMIO_STEP);
        if (b[VREG_MAGIC / 4] == VIRTIO_MAGIC_VAL &&
            b[VREG_VERSION / 4] == 2U &&
            b[VREG_DEVICE_ID / 4] == VIRTIO_DEV_BLK) {
            blk_base = b;
            break;
        }
    }
    if (!blk_base) return -1;

    vw(VREG_STATUS, 0);
    vw(VREG_STATUS, 1 | 2); /* ACKNOWLEDGE | DRIVER */
    vw(VREG_DEV_FEAT_SEL, 1);
    (void)vr(VREG_DEV_FEAT);
    vw(VREG_DRV_FEAT_SEL, 1);
    vw(VREG_DRV_FEAT, 1); /* VIRTIO_F_VERSION_1 */
    vw(VREG_DRV_FEAT_SEL, 0);
    vw(VREG_DRV_FEAT, 0);
    vw(VREG_STATUS, 1 | 2 | 8); /* + FEATURES_OK */

    if (!(vr(VREG_STATUS) & 8U)) return -1;

    uint8_t *page = (uint8_t *)pmm_alloc();
    if (!page) return -1;
    vq_desc    = (vq_desc_t *)(page + 0);
    vq_avail   = (vq_avail_t *)(page + 512);
    vq_used    = (vq_used_t *)(page + 1024);
    req_hdr    = (virtio_blk_hdr_t *)(page + 2048);
    req_status = (uint8_t *)(page + 2112);

    vw(VREG_QUEUE_SEL, 0);
    if (vr(VREG_QUEUE_MAX) < QSIZE) return -1;
    vw(VREG_QUEUE_NUM, QSIZE);
    uint64_t pa = (uint64_t)(uintptr_t)vq_desc;
    vw(VREG_DESC_LO, (uint32_t)pa);
    vw(VREG_DESC_HI, (uint32_t)(pa >> 32));
    pa = (uint64_t)(uintptr_t)vq_avail;
    vw(VREG_AVAIL_LO, (uint32_t)pa);
    vw(VREG_AVAIL_HI, (uint32_t)(pa >> 32));
    pa = (uint64_t)(uintptr_t)vq_used;
    vw(VREG_USED_LO, (uint32_t)pa);
    vw(VREG_USED_HI, (uint32_t)(pa >> 32));
    vw(VREG_QUEUE_READY, 1);
    vw(VREG_STATUS, 1 | 2 | 8 | 4); /* + DRIVER_OK */
    last_used = 0;
    return 0;
}

static int virtio_blk_rw(uint64_t sector, void *buf, int is_write) {
    if (!blk_base) return -1;
    req_hdr->type = is_write ? 1U : 0U;
    req_hdr->reserved = 0;
    req_hdr->sector = sector;
    *req_status = 0xFFU;

    vq_desc[0].addr  = (uint64_t)(uintptr_t)req_hdr;
    vq_desc[0].len   = sizeof(*req_hdr);
    vq_desc[0].flags = VDESC_F_NEXT;
    vq_desc[0].next  = 1;

    vq_desc[1].addr  = (uint64_t)(uintptr_t)buf;
    vq_desc[1].len   = 512U;
    vq_desc[1].flags = (uint16_t)(VDESC_F_NEXT | (is_write ? 0U : VDESC_F_WRITE));
    vq_desc[1].next  = 2;

    vq_desc[2].addr  = (uint64_t)(uintptr_t)req_status;
    vq_desc[2].len   = 1U;
    vq_desc[2].flags = VDESC_F_WRITE;
    vq_desc[2].next  = 0;

    vq_avail->ring[vq_avail->idx % QSIZE] = 0;
    dmb_sy();
    vq_avail->idx++;
    dmb_sy();
    vw(VREG_QUEUE_NOTIFY, 0);

    for (uint32_t spin = 0; spin < 10000000U; spin++) {
        dmb_sy();
        if (vq_used->idx != last_used) {
            last_used = vq_used->idx;
            uint32_t isr = vr(VREG_IRQ_STATUS);
            if (isr) vw(VREG_IRQ_ACK, isr);
            return (*req_status == 0U) ? 0 : -1;
        }
    }
    return -1;
}

int virtio_blk_read(uint64_t sector, void *buf) {
    return virtio_blk_rw(sector, buf, 0);
}

int virtio_blk_write(uint64_t sector, const void *buf) {
    return virtio_blk_rw(sector, (void *)(uintptr_t)buf, 1);
}
