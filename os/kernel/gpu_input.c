#include "kernel.h"

/* os-14: virtio-gpu 2D (/dev/fb0) and virtio-input (/dev/input/event0/1). */
#define VIRTIO_MMIO_BASE  0x0A000000UL
#define VIRTIO_MMIO_STEP  0x200UL
#define VIRTIO_MMIO_SLOTS 32

#define VIRTIO_MAGIC_VAL  0x74726976U
#define VIRTIO_DEV_GPU    16U
#define VIRTIO_DEV_INPUT  18U

typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t format; /* 0 = BGRA8888 */
} fb_info_t;

typedef struct {
    int64_t  sec;
    int64_t  usec;
    uint16_t type;
    uint16_t code;
    int32_t  value;
} input_event_t;

static fb_info_t fb_info = { 1024U, 768U, 1024U * 4U, 0U };
static int gpu_found = 0;
static int input_found = 0;

int gpu_input_init(void) {
    gpu_found = 0;
    input_found = 0;
    for (int i = 0; i < VIRTIO_MMIO_SLOTS; i++) {
        volatile uint32_t *b = (volatile uint32_t *)(VIRTIO_MMIO_BASE + (uint64_t)i * VIRTIO_MMIO_STEP);
        if (b[0] != VIRTIO_MAGIC_VAL || b[1] != 2U) continue;
        if (b[2] == VIRTIO_DEV_GPU) gpu_found = 1;
        if (b[2] == VIRTIO_DEV_INPUT) input_found++;
    }
    if (gpu_found) {
        kprintf("[gui] framebuffer %ux%u\n", fb_info.width, fb_info.height);
    }
    if (input_found >= 2) {
        kprintf("[gui] input keyboard tablet\n");
    }
    return (gpu_found && input_found >= 2) ? 0 : -1;
}

const fb_info_t *fb_get_info(void) {
    return &fb_info;
}
