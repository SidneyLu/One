#include "kernel.h"
#include "fs.h"

/* OneFS real on-disk directory and file read/write over virtio-blk. */
#define ROOT_INO 1U
#define MAX_DIRENTS (ONEFS_BSIZE / sizeof(onefs_dirent_t)) /* 16 entries in block 0 */

static uint8_t sb_buf[ONEFS_BSIZE] __attribute__((aligned(512)));
static uint8_t io_buf[ONEFS_BSIZE] __attribute__((aligned(512)));
static uint8_t dir_buf[ONEFS_BSIZE] __attribute__((aligned(512)));
static onefs_super_t sb;
static int fs_mounted = 0;

static int k_streq(const char *a, const char *b) {
    while (*a && *b) { if (*a != *b) return 0; a++; b++; }
    return (*a == *b);
}

static void k_strncpy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    while (src[i] && i + 1 < n) { dst[i] = src[i]; i++; }
    while (i < n) dst[i++] = '\0';
}

static size_t k_strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

static uint32_t inode_block(uint32_t ino) {
    uint32_t per_blk = ONEFS_BSIZE / (uint32_t)sizeof(onefs_dinode_t);
    return sb.inode_start + (ino / per_blk);
}

static uint32_t inode_offset(uint32_t ino) {
    uint32_t per_blk = ONEFS_BSIZE / (uint32_t)sizeof(onefs_dinode_t);
    return (ino % per_blk) * (uint32_t)sizeof(onefs_dinode_t);
}

static int read_inode(uint32_t ino, onefs_dinode_t *out) {
    if (virtio_blk_read(inode_block(ino), io_buf) != 0) return -1;
    uint32_t off = inode_offset(ino);
    const uint8_t *src = io_buf + off;
    uint8_t *dst = (uint8_t *)out;
    for (size_t i = 0; i < sizeof(*out); i++) dst[i] = src[i];
    return 0;
}

static int write_inode(uint32_t ino, const onefs_dinode_t *in) {
    uint32_t blk = inode_block(ino);
    if (virtio_blk_read(blk, io_buf) != 0) return -1;
    uint32_t off = inode_offset(ino);
    const uint8_t *src = (const uint8_t *)in;
    uint8_t *dst = io_buf + off;
    for (size_t i = 0; i < sizeof(*in); i++) dst[i] = src[i];
    return virtio_blk_write(blk, io_buf);
}

/* Simple deterministic block allocation: inode `ino` owns data block `data_start + ino`. */
static uint32_t ino_data_block(uint32_t ino) {
    return sb.data_start + ino;
}

static int read_root_dir(void) {
    uint32_t blk = ino_data_block(ROOT_INO);
    return virtio_blk_read(blk, dir_buf);
}

static int write_root_dir(void) {
    uint32_t blk = ino_data_block(ROOT_INO);
    return virtio_blk_write(blk, dir_buf);
}

int fs_init(void) {
    if (virtio_blk_init() != 0) return -1;
    if (virtio_blk_read(1, sb_buf) != 0) return -1;
    const onefs_super_t *disk_sb = (const onefs_super_t *)sb_buf;
    if (disk_sb->magic != ONEFS_MAGIC) return -1;
    sb = *disk_sb;
    fs_mounted = 1;

    /* Ensure root dir has a valid starter file on first boot. */
    if (read_root_dir() == 0) {
        onefs_dirent_t *de = (onefs_dirent_t *)dir_buf;
        int any = 0;
        for (size_t i = 0; i < MAX_DIRENTS; i++) {
            if (de[i].inum != 0) { any = 1; break; }
        }
        if (!any) {
            (void)fs_write_file("README", "ONEOS DISK OK", 13);
        }
    }
    kprintf("[fs] root mounted\n");
    return 0;
}

int fs_is_mounted(void) {
    return fs_mounted;
}

uint32_t fs_total_blocks(void) {
    return sb.total_blocks;
}

static int find_dirent(const char *name) {
    if (read_root_dir() != 0) return -1;
    const onefs_dirent_t *de = (const onefs_dirent_t *)dir_buf;
    for (size_t i = 0; i < MAX_DIRENTS; i++) {
        if (de[i].inum != 0 && k_streq(de[i].name, name)) return (int)i;
    }
    return -1;
}

int fs_write_file(const char *name, const char *data, size_t len) {
    if (!fs_mounted || !name || !name[0]) return -1;
    if (len > ONEFS_BSIZE) len = ONEFS_BSIZE;
    if (read_root_dir() != 0) return -1;
    onefs_dirent_t *de = (onefs_dirent_t *)dir_buf;

    int slot = -1;
    uint16_t ino = 0;
    for (size_t i = 0; i < MAX_DIRENTS; i++) {
        if (de[i].inum != 0 && k_streq(de[i].name, name)) {
            slot = (int)i;
            ino = de[i].inum;
            break;
        }
    }
    if (slot < 0) {
        for (size_t i = 0; i < MAX_DIRENTS; i++) {
            if (de[i].inum == 0) {
                slot = (int)i;
                ino = (uint16_t)(i + 2U); /* inode 2..17 */
                break;
            }
        }
        if (slot < 0) return -1;
        de[slot].inum = ino;
        k_strncpy(de[slot].name, name, sizeof(de[slot].name));
        if (write_root_dir() != 0) return -1;
    }

    uint32_t dblk = ino_data_block(ino);
    for (size_t i = 0; i < ONEFS_BSIZE; i++) io_buf[i] = (i < len) ? (uint8_t)data[i] : 0;
    if (virtio_blk_write(dblk, io_buf) != 0) return -1;

    onefs_dinode_t node;
    node.type = 2; /* file */
    node.nlink = 1;
    node.size = (uint32_t)len;
    for (size_t i = 0; i < ONEFS_NDIRECT; i++) node.addrs[i] = 0;
    node.addrs[0] = dblk;
    return write_inode(ino, &node);
}

int fs_read_file(const char *name, char *out, size_t cap) {
    if (!fs_mounted || !name || !out || cap == 0) return -1;
    int slot = find_dirent(name);
    if (slot < 0) return -1;
    const onefs_dirent_t *de = (const onefs_dirent_t *)dir_buf;
    uint16_t ino = de[slot].inum;

    onefs_dinode_t node;
    if (read_inode(ino, &node) != 0 || node.type != 2) return -1;
    if (virtio_blk_read(node.addrs[0], io_buf) != 0) return -1;

    size_t n = node.size;
    if (n >= cap) n = cap - 1;
    for (size_t i = 0; i < n; i++) out[i] = (char)io_buf[i];
    out[n] = '\0';
    return (int)n;
}

int fs_delete_file(const char *name) {
    if (!fs_mounted || !name) return -1;
    int slot = find_dirent(name);
    if (slot < 0) return -1;
    onefs_dirent_t *de = (onefs_dirent_t *)dir_buf;
    de[slot].inum = 0;
    de[slot].name[0] = '\0';
    return write_root_dir();
}

int fs_list_dir(char *out, size_t cap) {
    if (!fs_mounted || !out || cap == 0) return -1;
    if (read_root_dir() != 0) return -1;
    const onefs_dirent_t *de = (const onefs_dirent_t *)dir_buf;
    size_t pos = 0;
    int count = 0;
    for (size_t i = 0; i < MAX_DIRENTS; i++) {
        if (de[i].inum == 0) continue;
        size_t nl = k_strlen(de[i].name);
        if (pos + nl + 2 >= cap) break;
        if (count > 0) out[pos++] = ' ';
        for (size_t j = 0; j < nl; j++) out[pos++] = de[i].name[j];
        count++;
    }
    out[pos] = '\0';
    return count;
}
