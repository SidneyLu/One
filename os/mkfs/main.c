/* mkfs: OneFS disk image builder (os-07). */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../kernel/include/fs.h"

static uint64_t parse_size(const char *s) {
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, 0);
    if (end == s) return 0;
    if (*end == 'k' || *end == 'K') v *= 1024ULL;
    else if (*end == 'm' || *end == 'M') v *= 1024ULL * 1024ULL;
    else if (*end == 'g' || *end == 'G') v *= 1024ULL * 1024ULL * 1024ULL;
    return (uint64_t)v;
}

int main(int argc, char **argv) {
    const char *out_path = NULL;
    uint64_t img_size = 64ULL * 1024ULL * 1024ULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0) {
            puts("mkfs version 0.1");
            return 0;
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
            img_size = parse_size(argv[++i]);
        }
    }
    if (!out_path) {
        fputs("usage: mkfs -o fs.img [--size SIZE] [DIR]\n", stderr);
        return 1;
    }
    if (img_size < 16384ULL) img_size = 16384ULL;

    FILE *fp = fopen(out_path, "wb");
    if (!fp) {
        fprintf(stderr, "mkfs: cannot open '%s': %s\n", out_path, strerror(errno));
        return 1;
    }

    uint32_t total_blocks = (uint32_t)(img_size / ONEFS_BSIZE);
    uint8_t zero[ONEFS_BSIZE];
    memset(zero, 0, sizeof(zero));
    /* Write superblock at block 1; extend file to img_size sparsely. */
    if (fwrite(zero, 1, ONEFS_BSIZE, fp) != ONEFS_BSIZE) { fclose(fp); return 1; }

    onefs_super_t sb;
    memset(&sb, 0, sizeof(sb));
    sb.magic = ONEFS_MAGIC;
    sb.total_blocks = total_blocks;
    sb.ninodes = ONEFS_MAX_INO;
    sb.log_start = 2;
    sb.log_blocks = 8;
    sb.inode_start = 10;
    sb.data_start = 18;
    memcpy(zero, &sb, sizeof(sb));
    if (fwrite(zero, 1, ONEFS_BSIZE, fp) != ONEFS_BSIZE) { fclose(fp); return 1; }

    /* Root directory inode (ino 1) at block inode_start. */
    memset(zero, 0, sizeof(zero));
    onefs_dinode_t root;
    memset(&root, 0, sizeof(root));
    root.type = 1;
    root.nlink = 2;
    root.size = 0;
    if (fseek(fp, (long)(sb.inode_start * ONEFS_BSIZE + sizeof(onefs_dinode_t)), SEEK_SET) == 0) {
        (void)fwrite(&root, 1, sizeof(root), fp);
    }
    /* Extend file size. */
    if (fseek(fp, (long)(img_size - 1), SEEK_SET) == 0) {
        uint8_t b = 0;
        (void)fwrite(&b, 1, 1, fp);
    }
    fclose(fp);
    return 0;
}
