#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_elf.h"

#define AR_MAGIC "!<arch>\n"
#define AR_FMAG  "`\n"

typedef struct {
    char *path;
    char *name;
    uint8_t *data;
    size_t size;
    size_t ar_off;
} ar_member_t;

typedef struct {
    char *name;
    size_t member_idx;
} ar_sym_t;

static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static const char *base_name(const char *path) {
    const char *s = strrchr(path, '/');
    const char *b = strrchr(path, '\\');
    if (b && (!s || b > s)) s = b;
    return s ? s + 1 : path;
}

static uint8_t *read_file(const char *path, size_t *size_out) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    if (sz < 0) { fclose(fp); return NULL; }
    fseek(fp, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1);
    if (!buf) { fclose(fp); return NULL; }
    size_t rd = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    *size_out = rd;
    return buf;
}

static void write_ar_hdr(FILE *fp, const char *name, size_t size) {
    char hdr[60];
    memset(hdr, ' ', sizeof(hdr));
    size_t nl = strlen(name);
    if (nl > 16) nl = 16;
    memcpy(hdr, name, nl);
    char tmp[32];
    snprintf(tmp, sizeof(tmp), "%-12d", 0);
    memcpy(hdr + 16, tmp, 12);
    hdr[28] = '0';
    hdr[34] = '0';
    snprintf(tmp, sizeof(tmp), "%-8o", 0100644);
    memcpy(hdr + 40, tmp, 8);
    snprintf(tmp, sizeof(tmp), "%-10zu", size);
    memcpy(hdr + 48, tmp, 10);
    memcpy(hdr + 58, AR_FMAG, 2);
    fwrite(hdr, 1, 60, fp);
}

static void collect_syms_from_elf(const uint8_t *data, size_t size, size_t mem_idx,
                                  ar_sym_t **syms, size_t *sym_cnt, size_t *sym_cap) {
    if (size < 64 || data[0] != 0x7f || data[1] != 'E' || data[2] != 'L' || data[3] != 'F') return;
    if (data[4] != ONE_ELFCLASS64 || data[5] != ONE_ELFDATA2LSB) return;
    uint64_t shoff = 0; memcpy(&shoff, data + 40, 8);
    uint16_t shentsize = 0, shnum = 0;
    memcpy(&shentsize, data + 58, 2);
    memcpy(&shnum, data + 60, 2);
    if (shentsize < 64 || shoff + (uint64_t)shnum * shentsize > size) return;

    for (uint16_t i = 0; i < shnum; i++) {
        const uint8_t *sh = data + shoff + (uint64_t)i * shentsize;
        uint32_t sh_type = 0, sh_link = 0;
        uint64_t sym_off = 0, sym_sz = 0, sym_ent = 0;
        memcpy(&sh_type, sh + 4, 4);
        if (sh_type != ONE_SHT_SYMTAB) continue;
        memcpy(&sym_off, sh + 24, 8);
        memcpy(&sym_sz, sh + 32, 8);
        memcpy(&sh_link, sh + 40, 4);
        memcpy(&sym_ent, sh + 56, 8);
        if (sym_ent < 24 || sh_link >= shnum) continue;
        const uint8_t *str_sh = data + shoff + (uint64_t)sh_link * shentsize;
        uint64_t str_off = 0, str_sz = 0;
        memcpy(&str_off, str_sh + 24, 8);
        memcpy(&str_sz, str_sh + 32, 8);
        if (sym_off + sym_sz > size || str_off + str_sz > size) continue;

        size_t n = (size_t)(sym_sz / sym_ent);
        for (size_t j = 1; j < n; j++) {
            const uint8_t *sym = data + sym_off + j * sym_ent;
            uint32_t st_name = 0; memcpy(&st_name, sym + 0, 4);
            uint8_t st_info = sym[4];
            uint16_t st_shndx = 0; memcpy(&st_shndx, sym + 6, 2);
            uint8_t bind = ONE_ELF64_ST_BIND(st_info);
            if ((bind != ONE_STB_GLOBAL && bind != ONE_STB_WEAK) || st_shndx == ONE_SHN_UNDEF) continue;
            if (st_name >= str_sz) continue;
            const char *name = (const char *)(data + str_off + st_name);
            if (!*name) continue;
            if (*sym_cnt == *sym_cap) {
                *sym_cap = *sym_cap ? *sym_cap * 2 : 64;
                *syms = (ar_sym_t *)realloc(*syms, *sym_cap * sizeof(**syms));
            }
            size_t nl = strlen(name);
            char *copy = (char *)malloc(nl + 1);
            memcpy(copy, name, nl + 1);
            (*syms)[*sym_cnt].name = copy;
            (*syms)[*sym_cnt].member_idx = mem_idx;
            (*sym_cnt)++;
        }
    }
}

static int cmd_rcs(const char *ar_path, int nfiles, char **files) {
    ar_member_t *mems = (ar_member_t *)calloc((size_t)(nfiles ? nfiles : 1), sizeof(*mems));
    ar_sym_t *syms = NULL;
    size_t sym_cnt = 0, sym_cap = 0;

    char longnames[65536];
    size_t long_len = 0;
    char **hdr_names = (char **)calloc((size_t)(nfiles ? nfiles : 1), sizeof(char *));

    for (int i = 0; i < nfiles; i++) {
        mems[i].path = files[i];
        const char *bn = base_name(files[i]);
        mems[i].name = strdup(bn);
        mems[i].data = read_file(files[i], &mems[i].size);
        if (!mems[i].data) {
            fprintf(stderr, "one-ar: error: cannot open '%s'\n", files[i]);
            return 1;
        }
        collect_syms_from_elf(mems[i].data, mems[i].size, (size_t)i, &syms, &sym_cnt, &sym_cap);

        size_t nl = strlen(bn);
        if (nl <= 15) {
            char tmp[20];
            snprintf(tmp, sizeof(tmp), "%s/", bn);
            hdr_names[i] = strdup(tmp);
        } else {
            char tmp[20];
            snprintf(tmp, sizeof(tmp), "/%zu", long_len);
            hdr_names[i] = strdup(tmp);
            memcpy(longnames + long_len, bn, nl);
            long_len += nl;
            longnames[long_len++] = '/';
            longnames[long_len++] = '\n';
        }
    }

    /* Build '/' symbol index data. */
    size_t str_bytes = 0;
    for (size_t i = 0; i < sym_cnt; i++) str_bytes += strlen(syms[i].name) + 1;
    size_t symtab_sz = 4 + sym_cnt * 4 + str_bytes;

    size_t off = 8; /* !<arch>\n */
    if (sym_cnt > 0) {
        off += 60 + symtab_sz + (symtab_sz & 1);
    }
    if (long_len > 0) {
        off += 60 + long_len + (long_len & 1);
    }
    for (int i = 0; i < nfiles; i++) {
        mems[i].ar_off = off;
        off += 60 + mems[i].size + (mems[i].size & 1);
    }

    FILE *fp = fopen(ar_path, "wb");
    if (!fp) {
        fprintf(stderr, "one-ar: error: cannot create '%s'\n", ar_path);
        return 1;
    }
    fwrite(AR_MAGIC, 1, 8, fp);

    if (sym_cnt > 0) {
        write_ar_hdr(fp, "/", symtab_sz);
        uint8_t b[4];
        put_be32(b, (uint32_t)sym_cnt);
        fwrite(b, 1, 4, fp);
        for (size_t i = 0; i < sym_cnt; i++) {
            put_be32(b, (uint32_t)mems[syms[i].member_idx].ar_off);
            fwrite(b, 1, 4, fp);
        }
        for (size_t i = 0; i < sym_cnt; i++) {
            fwrite(syms[i].name, 1, strlen(syms[i].name) + 1, fp);
        }
        if (symtab_sz & 1) fputc('\n', fp);
    }

    if (long_len > 0) {
        write_ar_hdr(fp, "//", long_len);
        fwrite(longnames, 1, long_len, fp);
        if (long_len & 1) fputc('\n', fp);
    }

    for (int i = 0; i < nfiles; i++) {
        write_ar_hdr(fp, hdr_names[i], mems[i].size);
        fwrite(mems[i].data, 1, mems[i].size, fp);
        if (mems[i].size & 1) fputc('\n', fp);
    }

    fclose(fp);
    for (int i = 0; i < nfiles; i++) {
        free(mems[i].name);
        free(mems[i].data);
        free(hdr_names[i]);
    }
    free(mems);
    free(hdr_names);
    for (size_t i = 0; i < sym_cnt; i++) free(syms[i].name);
    free(syms);
    return 0;
}

static int cmd_list_or_extract(const char *ar_path, int extract) {
    size_t sz = 0;
    uint8_t *buf = read_file(ar_path, &sz);
    if (!buf || sz < 8 || memcmp(buf, AR_MAGIC, 8) != 0) {
        fprintf(stderr, "one-ar: error: '%s' is not a valid archive\n", ar_path);
        free(buf);
        return 1;
    }

    const char *longtab = NULL;
    size_t longsz = 0;
    size_t pos = 8;
    while (pos + 60 <= sz) {
        const char *hdr = (const char *)(buf + pos);
        char ssz[11];
        memcpy(ssz, hdr + 48, 10);
        ssz[10] = '\0';
        size_t msz = (size_t)strtoull(ssz, NULL, 10);
        const uint8_t *mdata = buf + pos + 60;
        if (pos + 60 + msz > sz) break;

        if (hdr[0] == '/' && hdr[1] == ' ') {
            /* symbol table */
        } else if (hdr[0] == '/' && hdr[1] == '/') {
            longtab = (const char *)mdata;
            longsz = msz;
        } else {
            char name[256];
            if (hdr[0] == '/' && hdr[1] >= '0' && hdr[1] <= '9' && longtab) {
                size_t loff = (size_t)strtoull(hdr + 1, NULL, 10);
                size_t k = 0;
                while (loff + k < longsz && longtab[loff + k] != '/' && longtab[loff + k] != '\n' && k + 1 < sizeof(name)) {
                    name[k] = longtab[loff + k];
                    k++;
                }
                name[k] = '\0';
            } else {
                size_t k = 0;
                while (k < 16 && hdr[k] != '/' && hdr[k] != '\0') {
                    name[k] = hdr[k];
                    k++;
                }
                while (k > 0 && name[k - 1] == ' ') k--;
                name[k] = '\0';
            }
            if (extract) {
                FILE *out = fopen(name, "wb");
                if (!out) { fprintf(stderr, "one-ar: error: cannot write '%s'\n", name); free(buf); return 1; }
                fwrite(mdata, 1, msz, out);
                fclose(out);
            } else {
                puts(name);
            }
        }
        pos += 60 + msz + (msz & 1);
    }

    free(buf);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "--version") == 0) {
        puts("one-ar version 0.1.0");
        return 0;
    }
    if (argc < 3) {
        fputs("usage: one-ar rcs <lib.a> <obj...>\n       one-ar t|x <lib.a>\n", stderr);
        return 1;
    }
    const char *op = argv[1];
    if (strchr(op, 'r')) {
        return cmd_rcs(argv[2], argc - 3, argv + 3);
    }
    if (strcmp(op, "t") == 0) {
        return cmd_list_or_extract(argv[2], 0);
    }
    if (strcmp(op, "x") == 0) {
        return cmd_list_or_extract(argv[2], 1);
    }
    fprintf(stderr, "one-ar: error: unsupported operation '%s'\n", op);
    return 1;
}
