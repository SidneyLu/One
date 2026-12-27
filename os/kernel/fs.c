#include "kernel.h"
#include "fs.h"

static uint8_t sb_buf[ONEFS_BSIZE] __attribute__((aligned(512)));
static onefs_super_t sb;
static int fs_mounted = 0;

int fs_init(void) {
    if (virtio_blk_init() != 0) {
        return -1;
    }
    if (virtio_blk_read(1, sb_buf) != 0) {
        return -1;
    }
    const onefs_super_t *disk_sb = (const onefs_super_t *)sb_buf;
    if (disk_sb->magic != ONEFS_MAGIC) {
        return -1;
    }
    sb = *disk_sb;
    fs_mounted = 1;
    kprintf("[fs] root mounted\n");
    return 0;
}

int fs_is_mounted(void) {
    return fs_mounted;
}

uint32_t fs_total_blocks(void) {
    return sb.total_blocks;
}
