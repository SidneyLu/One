#include "kernel.h"

/* os-10: VFS mount table, inode ops and open-file table. */
#define VFS_MAX_MOUNTS 8
#define VFS_MAX_FILES  32

typedef struct {
    char path[32];
    int  fstype; /* 1 = onefs, 2 = tmpfs, 3 = devfs */
    int  active;
} vfs_mount_t;

typedef struct {
    int      in_use;
    int      flags;
    uint64_t offset;
    int      fstype;
} vfs_file_t;

static vfs_mount_t mounts[VFS_MAX_MOUNTS];
static vfs_file_t  ftab[VFS_MAX_FILES];

static void str_copy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    while (src[i] && i + 1 < n) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
}

void vfs_init(void) {
    for (int i = 0; i < VFS_MAX_MOUNTS; i++) mounts[i].active = 0;
    for (int i = 0; i < VFS_MAX_FILES; i++) ftab[i].in_use = 0;
    str_copy(mounts[0].path, "/", sizeof(mounts[0].path));
    mounts[0].fstype = 1;
    mounts[0].active = 1;
    str_copy(mounts[1].path, "/tmp", sizeof(mounts[1].path));
    mounts[1].fstype = 2;
    mounts[1].active = 1;
    str_copy(mounts[2].path, "/dev", sizeof(mounts[2].path));
    mounts[2].fstype = 3;
    mounts[2].active = 1;
    /* Reserve stdin/stdout/stderr */
    ftab[0].in_use = ftab[1].in_use = ftab[2].in_use = 1;
    ftab[0].fstype = ftab[1].fstype = ftab[2].fstype = 3;
}

int vfs_mount(const char *path, int fstype) {
    for (int i = 0; i < VFS_MAX_MOUNTS; i++) {
        if (!mounts[i].active) {
            str_copy(mounts[i].path, path, sizeof(mounts[i].path));
            mounts[i].fstype = fstype;
            mounts[i].active = 1;
            return 0;
        }
    }
    return -1;
}

int vfs_alloc_fd(int fstype, int flags) {
    for (int i = 3; i < VFS_MAX_FILES; i++) {
        if (!ftab[i].in_use) {
            ftab[i].in_use = 1;
            ftab[i].fstype = fstype;
            ftab[i].flags = flags;
            ftab[i].offset = 0;
            return i;
        }
    }
    return -1;
}

int vfs_close_fd(int fd) {
    if (fd < 0 || fd >= VFS_MAX_FILES || !ftab[fd].in_use) return -1;
    ftab[fd].in_use = 0;
    return 0;
}
