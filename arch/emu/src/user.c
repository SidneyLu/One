#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "emu_internal.h"

#define USER_PAGE_SIZE   4096ULL
#define USER_STACK_SIZE  (8ULL * 1024 * 1024)
#define USER_STACK_TOP   0x00007fff80000000ULL
#define USER_BRK_MAX     (64ULL * 1024 * 1024)
#define USER_MMAP_BASE   0x000020000000ULL
#define USER_MAX_REGIONS 512

/* AArch64 open flags (docs/spec/syscalls.md §2). */
#define AA64_AT_FDCWD     (-100)
#define AA64_O_RDONLY     0
#define AA64_O_WRONLY     1
#define AA64_O_RDWR       2
#define AA64_O_CREAT      0100
#define AA64_O_EXCL       0200
#define AA64_O_NOCTTY     0400
#define AA64_O_TRUNC      01000
#define AA64_O_APPEND     02000
#define AA64_O_NONBLOCK   04000
#define AA64_O_DIRECTORY  040000
#define AA64_O_CLOEXEC    02000000

#define AA64_MAP_ANONYMOUS 0x20
#define AA64_ENOSYS        38
#define AA64_EINVAL        22
#define AA64_ENOMEM        12
#define AA64_EFAULT        14
#define AA64_EBADF         9

typedef struct {
    uint64_t base;
    uint64_t size;
    uint8_t *data;
    int is_mmap;
} user_region_t;

typedef struct {
    user_region_t regions[USER_MAX_REGIONS];
    size_t region_count;
    uint64_t brk_base;
    uint64_t brk_cur;
    uint64_t brk_cap;
    size_t brk_region_idx;
    uint64_t mmap_next;
} emu_user_t;

static uint64_t align_up(uint64_t v, uint64_t a) {
    return (v + a - 1ULL) & ~(a - 1ULL);
}

static uint16_t rd16le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64le(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v |= (uint64_t)p[i] << (i * 8);
    }
    return v;
}

static int add_region(emu_user_t *u, uint64_t base, uint64_t size, int is_mmap, size_t *idx_out) {
    if (u->region_count >= USER_MAX_REGIONS) {
        return -1;
    }
    uint8_t *data = (uint8_t *)calloc(1, (size_t)size);
    if (!data) {
        return -1;
    }
    size_t idx = u->region_count++;
    u->regions[idx].base = base;
    u->regions[idx].size = size;
    u->regions[idx].data = data;
    u->regions[idx].is_mmap = is_mmap;
    if (idx_out) {
        *idx_out = idx;
    }
    return 0;
}

static user_region_t *find_region(emu_user_t *u, uint64_t addr, size_t len) {
    for (size_t i = 0; i < u->region_count; i++) {
        user_region_t *r = &u->regions[i];
        if (!r->data) continue;
        if (addr >= r->base && (addr - r->base) <= r->size && len <= (size_t)(r->size - (addr - r->base))) {
            return r;
        }
    }
    return NULL;
}

int emu_user_read(one_emu_t *e, uint64_t addr, void *buf, size_t len) {
    emu_user_t *u = (emu_user_t *)e->user;
    if (!u) return ONE_EMU_ERROR;
    if (len == 0) return ONE_EMU_OK;
    user_region_t *r = find_region(u, addr, len);
    if (r) {
        memcpy(buf, r->data + (addr - r->base), len);
        return ONE_EMU_OK;
    }
    /* Handle reads spanning adjacent regions byte-by-byte. */
    uint8_t *dst = (uint8_t *)buf;
    for (size_t i = 0; i < len; i++) {
        user_region_t *rb = find_region(u, addr + i, 1);
        if (!rb) {
            fprintf(stderr, "one-emu: user segfault reading 0x%016llx\n", (unsigned long long)(addr + i));
            return ONE_EMU_ERROR;
        }
        dst[i] = rb->data[(addr + i) - rb->base];
    }
    return ONE_EMU_OK;
}

int emu_user_write(one_emu_t *e, uint64_t addr, const void *buf, size_t len) {
    emu_user_t *u = (emu_user_t *)e->user;
    if (!u) return ONE_EMU_ERROR;
    if (len == 0) return ONE_EMU_OK;
    user_region_t *r = find_region(u, addr, len);
    if (r) {
        memcpy(r->data + (addr - r->base), buf, len);
        return ONE_EMU_OK;
    }
    const uint8_t *src = (const uint8_t *)buf;
    for (size_t i = 0; i < len; i++) {
        user_region_t *rb = find_region(u, addr + i, 1);
        if (!rb) {
            fprintf(stderr, "one-emu: user segfault writing 0x%016llx\n", (unsigned long long)(addr + i));
            return ONE_EMU_ERROR;
        }
        rb->data[(addr + i) - rb->base] = src[i];
    }
    return ONE_EMU_OK;
}

static int read_cstr(one_emu_t *e, uint64_t addr, char *buf, size_t max_len) {
    for (size_t i = 0; i < max_len; i++) {
        uint8_t ch = 0;
        if (emu_user_read(e, addr + i, &ch, 1) != ONE_EMU_OK) {
            return -AA64_EFAULT;
        }
        buf[i] = (char)ch;
        if (ch == '\0') {
            return 0;
        }
    }
    return -36; /* ENAMETOOLONG */
}

void emu_user_free(one_emu_t *e) {
    if (!e || !e->user) return;
    emu_user_t *u = (emu_user_t *)e->user;
    for (size_t i = 0; i < u->region_count; i++) {
        free(u->regions[i].data);
    }
    free(u);
    e->user = NULL;
}

int emu_user_init(one_emu_t *e, const char *elf_path, int argc, char **argv,
                  uint64_t *entry_pc, uint64_t *init_sp) {
    emu_user_t *u = (emu_user_t *)calloc(1, sizeof(*u));
    if (!u) return ONE_EMU_ERROR;
    e->user = u;
    e->user_mode = 1;
    u->mmap_next = USER_MMAP_BASE;

    FILE *fp = fopen(elf_path, "rb");
    if (!fp) {
        fprintf(stderr, "one-emu: error: cannot open '%s'\n", elf_path);
        return ONE_EMU_ERROR;
    }

    uint8_t ehdr[64];
    if (fread(ehdr, 1, sizeof(ehdr), fp) != sizeof(ehdr) ||
        ehdr[0] != 0x7f || ehdr[1] != 'E' || ehdr[2] != 'L' || ehdr[3] != 'F' ||
        ehdr[4] != 2 || ehdr[5] != 1 || rd16le(ehdr + 18) != 183) {
        fprintf(stderr, "one-emu: error: '%s' is not a valid AArch64 ELF64 binary\n", elf_path);
        fclose(fp);
        return ONE_EMU_ERROR;
    }

    uint64_t e_entry = rd64le(ehdr + 24);
    uint64_t e_phoff = rd64le(ehdr + 32);
    uint16_t e_phentsize = rd16le(ehdr + 54);
    uint16_t e_phnum = rd16le(ehdr + 56);

    uint64_t highest = 0;
    uint64_t phdr_vaddr = 0;
    int first_load = 1;

    for (uint16_t i = 0; i < e_phnum; i++) {
        uint8_t phdr[56];
        if (fseek(fp, (long)(e_phoff + (uint64_t)i * e_phentsize), SEEK_SET) != 0 ||
            fread(phdr, 1, sizeof(phdr), fp) != sizeof(phdr)) {
            fclose(fp);
            return ONE_EMU_ERROR;
        }
        uint32_t p_type = rd32le(phdr + 0);
        if (p_type != 1) continue; /* PT_LOAD */

        uint64_t p_offset = rd64le(phdr + 8);
        uint64_t p_vaddr = rd64le(phdr + 16);
        uint64_t p_filesz = rd64le(phdr + 32);
        uint64_t p_memsz = rd64le(phdr + 40);

        if (first_load) {
            phdr_vaddr = p_vaddr + e_phoff;
            first_load = 0;
        }
        if (p_offset <= e_phoff && e_phoff < p_offset + p_filesz) {
            phdr_vaddr = p_vaddr + (e_phoff - p_offset);
        }

        uint64_t seg_start = p_vaddr & ~(USER_PAGE_SIZE - 1ULL);
        uint64_t seg_end = align_up(p_vaddr + p_memsz, USER_PAGE_SIZE);
        uint64_t seg_size = seg_end - seg_start;
        size_t ridx = 0;
        if (add_region(u, seg_start, seg_size, 0, &ridx) != 0) {
            fclose(fp);
            return ONE_EMU_ERROR;
        }
        if (p_filesz > 0) {
            uint8_t *dst = u->regions[ridx].data + (p_vaddr - seg_start);
            if (fseek(fp, (long)p_offset, SEEK_SET) != 0 ||
                fread(dst, 1, (size_t)p_filesz, fp) != (size_t)p_filesz) {
                fclose(fp);
                return ONE_EMU_ERROR;
            }
        }
        if (seg_end > highest) {
            highest = seg_end;
        }
    }
    fclose(fp);

    /* Initial brk heap region (pre-allocate 64 MiB zero-filled, track brk_cur). */
    u->brk_base = align_up(highest, USER_PAGE_SIZE);
    u->brk_cur = u->brk_base;
    u->brk_cap = USER_BRK_MAX;
    if (add_region(u, u->brk_base, u->brk_cap, 0, &u->brk_region_idx) != 0) {
        return ONE_EMU_ERROR;
    }

    /* Stack region. */
    uint64_t stack_base = USER_STACK_TOP - USER_STACK_SIZE;
    if (add_region(u, stack_base, USER_STACK_SIZE, 0, NULL) != 0) {
        return ONE_EMU_ERROR;
    }

    /* Build initial stack (docs/spec/abi.md §5). */
    uint64_t sp = USER_STACK_TOP;
    const char *envp[] = {"PATH=/usr/bin:/bin", "TERM=dumb", NULL};
    int envc = 2;

    uint64_t argv_addrs[128];
    int safe_argc = (argc < 127) ? argc : 127;
    for (int i = safe_argc - 1; i >= 0; i--) {
        size_t len = strlen(argv[i]) + 1;
        sp -= len;
        emu_user_write(e, sp, argv[i], len);
        argv_addrs[i] = sp;
    }

    uint64_t env_addrs[8];
    for (int i = envc - 1; i >= 0; i--) {
        size_t len = strlen(envp[i]) + 1;
        sp -= len;
        emu_user_write(e, sp, envp[i], len);
        env_addrs[i] = sp;
    }

    uint8_t rnd[16];
    for (int i = 0; i < 16; i++) {
        rnd[i] = (uint8_t)(0x5au ^ (i * 17));
    }
    sp -= 16;
    emu_user_write(e, sp, rnd, 16);
    uint64_t at_random = sp;

    /* Align sp to 16 bytes. */
    sp &= ~15ULL;

    /* Auxiliary vector pairs. */
    uint64_t auxv[][2] = {
        {3,  phdr_vaddr},
        {4,  e_phentsize},
        {5,  e_phnum},
        {6,  USER_PAGE_SIZE},
        {9,  e_entry},
        {11, 0}, /* AT_UID */
        {12, 0}, /* AT_EUID */
        {13, 0}, /* AT_GID */
        {14, 0}, /* AT_EGID */
        {16, (1ULL << 0) | (1ULL << 1) | (1ULL << 8) | (1ULL << 22)}, /* AT_HWCAP: fp,asimd,atomics,sve */
        {17, 100}, /* AT_CLKTCK */
        {25, at_random},
        {26, (1ULL << 1)}, /* AT_HWCAP2: sve2 */
        {0,  0},
    };
    size_t auxc = sizeof(auxv) / sizeof(auxv[0]);

    size_t total_slots = 1 + (size_t)safe_argc + 1 + (size_t)envc + 1 + auxc * 2;
    if (total_slots & 1) {
        sp -= 8; /* ensure final sp is 16-byte aligned */
    }

    /* Push auxv, envp, argv, argc downward. */
    for (int i = (int)auxc - 1; i >= 0; i--) {
        sp -= 16;
        emu_user_write(e, sp, &auxv[i][0], 8);
        emu_user_write(e, sp + 8, &auxv[i][1], 8);
    }
    uint64_t zero = 0;
    sp -= 8;
    emu_user_write(e, sp, &zero, 8);
    for (int i = envc - 1; i >= 0; i--) {
        sp -= 8;
        emu_user_write(e, sp, &env_addrs[i], 8);
    }
    sp -= 8;
    emu_user_write(e, sp, &zero, 8);
    for (int i = safe_argc - 1; i >= 0; i--) {
        sp -= 8;
        emu_user_write(e, sp, &argv_addrs[i], 8);
    }
    uint64_t argc64 = (uint64_t)safe_argc;
    sp -= 8;
    emu_user_write(e, sp, &argc64, 8);

    *entry_pc = e_entry;
    *init_sp = sp;
    return ONE_EMU_OK;
}

static int translate_open_flags(int f) {
    int hf = f & 3; /* O_RDONLY / O_WRONLY / O_RDWR */
    if (f & AA64_O_CREAT)     hf |= O_CREAT;
    if (f & AA64_O_EXCL)      hf |= O_EXCL;
    if (f & AA64_O_NOCTTY)    hf |= O_NOCTTY;
    if (f & AA64_O_TRUNC)     hf |= O_TRUNC;
    if (f & AA64_O_APPEND)    hf |= O_APPEND;
    if (f & AA64_O_NONBLOCK)  hf |= O_NONBLOCK;
    if (f & AA64_O_DIRECTORY) hf |= O_DIRECTORY;
    if (f & AA64_O_CLOEXEC)   hf |= O_CLOEXEC;
    return hf;
}

static void write_aa64_stat(uint8_t out[128], const struct stat *st) {
    memset(out, 0, 128);
    uint64_t v;
    uint32_t u32;
    v = (uint64_t)st->st_dev;        memcpy(out + 0, &v, 8);
    v = (uint64_t)st->st_ino;        memcpy(out + 8, &v, 8);
    u32 = (uint32_t)st->st_mode;     memcpy(out + 16, &u32, 4);
    u32 = (uint32_t)st->st_nlink;    memcpy(out + 20, &u32, 4);
    u32 = (uint32_t)st->st_uid;      memcpy(out + 24, &u32, 4);
    u32 = (uint32_t)st->st_gid;      memcpy(out + 28, &u32, 4);
    v = (uint64_t)st->st_rdev;       memcpy(out + 32, &v, 8);
    v = (uint64_t)st->st_size;       memcpy(out + 48, &v, 8);
    u32 = (uint32_t)st->st_blksize;  memcpy(out + 56, &u32, 4);
    v = (uint64_t)st->st_blocks;     memcpy(out + 64, &v, 8);
    v = (uint64_t)st->st_atim.tv_sec;  memcpy(out + 72, &v, 8);
    v = (uint64_t)st->st_atim.tv_nsec; memcpy(out + 80, &v, 8);
    v = (uint64_t)st->st_mtim.tv_sec;  memcpy(out + 88, &v, 8);
    v = (uint64_t)st->st_mtim.tv_nsec; memcpy(out + 96, &v, 8);
    v = (uint64_t)st->st_ctim.tv_sec;  memcpy(out + 104, &v, 8);
    v = (uint64_t)st->st_ctim.tv_nsec; memcpy(out + 112, &v, 8);
}

int emu_user_syscall(one_emu_t *e) {
    emu_user_t *u = (emu_user_t *)e->user;
    uint64_t nr = e->st.x[8];
    uint64_t a0 = e->st.x[0];
    uint64_t a1 = e->st.x[1];
    uint64_t a2 = e->st.x[2];
    uint64_t a3 = e->st.x[3];
    uint64_t a4 = e->st.x[4];
    (void)a4;
    int64_t ret = -AA64_ENOSYS;

    switch (nr) {
    case 56: { /* openat */
        char path[4096];
        int rc = read_cstr(e, a1, path, sizeof(path));
        if (rc < 0) {
            ret = rc;
            break;
        }
        int dirfd = ((int)a0 == AA64_AT_FDCWD) ? AT_FDCWD : (int)a0;
        int flags = translate_open_flags((int)a2);
        int fd = openat(dirfd, path, flags, (mode_t)a3);
        ret = (fd < 0) ? -errno : fd;
        break;
    }
    case 57: { /* close */
        int fd = (int)a0;
        if (fd < 0) {
            ret = -AA64_EBADF;
        } else {
            int rc = close(fd);
            ret = (rc < 0) ? -errno : 0;
        }
        break;
    }
    case 62: { /* lseek */
        off_t rc = lseek((int)a0, (off_t)a1, (int)a2);
        ret = (rc < 0) ? -errno : (int64_t)rc;
        break;
    }
    case 63: { /* read */
        size_t count = (size_t)a2;
        if (count == 0) {
            ret = 0;
            break;
        }
        uint8_t *tmp = (uint8_t *)malloc(count);
        if (!tmp) {
            ret = -AA64_ENOMEM;
            break;
        }
        ssize_t n = read((int)a0, tmp, count);
        if (n < 0) {
            ret = -errno;
        } else if (emu_user_write(e, a1, tmp, (size_t)n) != ONE_EMU_OK) {
            ret = -AA64_EFAULT;
        } else {
            ret = (int64_t)n;
        }
        free(tmp);
        break;
    }
    case 64: { /* write */
        size_t count = (size_t)a2;
        if (count == 0) {
            ret = 0;
            break;
        }
        uint8_t *tmp = (uint8_t *)malloc(count);
        if (!tmp) {
            ret = -AA64_ENOMEM;
            break;
        }
        if (emu_user_read(e, a1, tmp, count) != ONE_EMU_OK) {
            free(tmp);
            ret = -AA64_EFAULT;
            break;
        }
        ssize_t n = write((int)a0, tmp, count);
        ret = (n < 0) ? -errno : (int64_t)n;
        free(tmp);
        break;
    }
    case 66: { /* writev */
        int fd = (int)a0;
        int iovcnt = (int)a2;
        int64_t total = 0;
        for (int i = 0; i < iovcnt; i++) {
            uint64_t base = 0, len = 0;
            if (emu_user_read(e, a1 + (uint64_t)i * 16, &base, 8) != ONE_EMU_OK ||
                emu_user_read(e, a1 + (uint64_t)i * 16 + 8, &len, 8) != ONE_EMU_OK) {
                total = -AA64_EFAULT;
                break;
            }
            if (len == 0) continue;
            uint8_t *tmp = (uint8_t *)malloc((size_t)len);
            if (!tmp) {
                total = -AA64_ENOMEM;
                break;
            }
            if (emu_user_read(e, base, tmp, (size_t)len) != ONE_EMU_OK) {
                free(tmp);
                total = -AA64_EFAULT;
                break;
            }
            ssize_t n = write(fd, tmp, (size_t)len);
            free(tmp);
            if (n < 0) {
                total = -errno;
                break;
            }
            total += (int64_t)n;
        }
        ret = total;
        break;
    }
    case 78: /* readlinkat */
        ret = -AA64_EINVAL;
        break;
    case 79: { /* newfstatat */
        char path[4096];
        int rc = read_cstr(e, a1, path, sizeof(path));
        if (rc < 0) {
            ret = rc;
            break;
        }
        int dirfd = ((int)a0 == AA64_AT_FDCWD) ? AT_FDCWD : (int)a0;
        struct stat st;
        if (fstatat(dirfd, path, &st, (int)a3) != 0) {
            ret = -errno;
            break;
        }
        uint8_t out[128];
        write_aa64_stat(out, &st);
        ret = (emu_user_write(e, a2, out, sizeof(out)) == ONE_EMU_OK) ? 0 : -AA64_EFAULT;
        break;
    }
    case 80: { /* fstat */
        struct stat st;
        if (fstat((int)a0, &st) != 0) {
            ret = -errno;
            break;
        }
        uint8_t out[128];
        write_aa64_stat(out, &st);
        ret = (emu_user_write(e, a1, out, sizeof(out)) == ONE_EMU_OK) ? 0 : -AA64_EFAULT;
        break;
    }
    case 93: /* exit */
    case 94: /* exit_group */
        e->halted = 1;
        e->exit_code = (int)(a0 & 0xFFu);
        return 0;
    case 96: /* set_tid_address */
        ret = 1000;
        break;
    case 113: { /* clock_gettime */
        struct timespec ts;
        clockid_t clk = (a0 == 0) ? CLOCK_REALTIME : CLOCK_MONOTONIC;
        if (clock_gettime(clk, &ts) != 0) {
            ret = -errno;
            break;
        }
        uint64_t out[2] = {(uint64_t)ts.tv_sec, (uint64_t)ts.tv_nsec};
        ret = (emu_user_write(e, a1, out, sizeof(out)) == ONE_EMU_OK) ? 0 : -AA64_EFAULT;
        break;
    }
    case 160: { /* uname */
        uint8_t uts[6 * 65];
        memset(uts, 0, sizeof(uts));
        strcpy((char *)(uts + 0 * 65), "Linux");
        strcpy((char *)(uts + 1 * 65), "one-emu");
        strcpy((char *)(uts + 2 * 65), "6.0.0");
        strcpy((char *)(uts + 3 * 65), "#1");
        strcpy((char *)(uts + 4 * 65), "aarch64");
        strcpy((char *)(uts + 5 * 65), "(none)");
        ret = (emu_user_write(e, a0, uts, sizeof(uts)) == ONE_EMU_OK) ? 0 : -AA64_EFAULT;
        break;
    }
    case 172: /* getpid */
        ret = 1000;
        break;
    case 173: /* getppid */
        ret = 1;
        break;
    case 174: /* getuid */
    case 175: /* geteuid */
    case 176: /* getgid */
    case 177: /* getegid */
        ret = 0;
        break;
    case 214: { /* brk */
        if (a0 == 0 || a0 < u->brk_base || a0 > u->brk_base + u->brk_cap) {
            ret = (int64_t)u->brk_cur;
        } else {
            u->brk_cur = a0;
            ret = (int64_t)u->brk_cur;
        }
        break;
    }
    case 215: { /* munmap */
        uint64_t addr = a0;
        for (size_t i = 0; i < u->region_count; i++) {
            if (u->regions[i].is_mmap && u->regions[i].base == addr && u->regions[i].data) {
                free(u->regions[i].data);
                u->regions[i].data = NULL;
                u->regions[i].size = 0;
                break;
            }
        }
        ret = 0;
        break;
    }
    case 222: { /* mmap */
        uint64_t len = align_up(a1, USER_PAGE_SIZE);
        int flags = (int)a3;
        if (!(flags & AA64_MAP_ANONYMOUS) || len == 0) {
            ret = -AA64_EINVAL;
            break;
        }
        uint64_t addr = u->mmap_next;
        if (add_region(u, addr, len, 1, NULL) != 0) {
            ret = -AA64_ENOMEM;
            break;
        }
        u->mmap_next += len;
        ret = (int64_t)addr;
        break;
    }
    case 261: /* prlimit64 */
    case 293: /* rseq */
        ret = -AA64_ENOSYS;
        break;
    case 278: { /* getrandom */
        size_t len = (size_t)a1;
        uint8_t *tmp = (uint8_t *)malloc(len ? len : 1);
        if (!tmp) {
            ret = -AA64_ENOMEM;
            break;
        }
        for (size_t i = 0; i < len; i++) {
            tmp[i] = (uint8_t)((i * 131u + 0x37u) & 0xFFu);
        }
        ret = (emu_user_write(e, a0, tmp, len) == ONE_EMU_OK) ? (int64_t)len : -AA64_EFAULT;
        free(tmp);
        break;
    }
    default:
        ret = -AA64_ENOSYS;
        break;
    }

    e->st.x[0] = (uint64_t)ret;
    return 0;
}
