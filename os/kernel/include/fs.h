#ifndef ONEOS_FS_H
#define ONEOS_FS_H

#include <stdint.h>

#define ONEFS_MAGIC   0x4F4E4546U /* "ONEF" */
#define ONEFS_BSIZE   512U
#define ONEFS_MAX_INO 128U
#define ONEFS_NDIRECT 10U

typedef struct {
    uint32_t magic;
    uint32_t total_blocks;
    uint32_t ninodes;
    uint32_t inode_start;
    uint32_t data_start;
    uint32_t log_start;
    uint32_t log_blocks;
    uint32_t reserved;
} onefs_super_t;

typedef struct {
    uint16_t type;   /* 0 = free, 1 = dir, 2 = file */
    uint16_t nlink;
    uint32_t size;
    uint32_t addrs[ONEFS_NDIRECT];
} onefs_dinode_t;

typedef struct {
    uint16_t inum;
    char     name[30];
} onefs_dirent_t;

#endif
