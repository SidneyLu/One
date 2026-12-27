#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emu_internal.h"

#define EI_MAG0       0
#define EI_MAG1       1
#define EI_MAG2       2
#define EI_MAG3       3
#define EI_CLASS      4
#define EI_DATA       5
#define ELFCLASS64    2
#define ELFDATA2LSB   1
#define EM_AARCH64    183
#define PT_LOAD       1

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

int one_emu_load(one_emu_t *e, uint64_t paddr, const void *img, size_t len) {
    return one_emu_write_phys(e, paddr, img, len);
}

int one_emu_load_elf(one_emu_t *e, const char *path, uint64_t *entry) {
    if (!e || !path || !entry) {
        return ONE_EMU_ERROR;
    }

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "one-emu: error: cannot open '%s'\n", path);
        return ONE_EMU_ERROR;
    }

    uint8_t ehdr[64];
    if (fread(ehdr, 1, sizeof(ehdr), fp) != sizeof(ehdr)) {
        fprintf(stderr, "one-emu: error: '%s' is too short to be an ELF64 file\n", path);
        fclose(fp);
        return ONE_EMU_ERROR;
    }

    if (ehdr[EI_MAG0] != 0x7f || ehdr[EI_MAG1] != 'E' || ehdr[EI_MAG2] != 'L' || ehdr[EI_MAG3] != 'F') {
        fprintf(stderr, "one-emu: error: '%s' is not an ELF file\n", path);
        fclose(fp);
        return ONE_EMU_ERROR;
    }
    if (ehdr[EI_CLASS] != ELFCLASS64 || ehdr[EI_DATA] != ELFDATA2LSB) {
        fprintf(stderr, "one-emu: error: '%s' must be 64-bit little-endian ELF\n", path);
        fclose(fp);
        return ONE_EMU_ERROR;
    }
    uint16_t e_machine = rd16le(ehdr + 18);
    if (e_machine != EM_AARCH64) {
        fprintf(stderr, "one-emu: error: '%s' has unsupported e_machine %u (expected %u)\n", path,
                (unsigned)e_machine, (unsigned)EM_AARCH64);
        fclose(fp);
        return ONE_EMU_ERROR;
    }

    uint64_t e_entry = rd64le(ehdr + 24);
    uint64_t e_phoff = rd64le(ehdr + 32);
    uint16_t e_phentsize = rd16le(ehdr + 54);
    uint16_t e_phnum = rd16le(ehdr + 56);

    if (e_phentsize < 56) {
        fprintf(stderr, "one-emu: error: '%s' has invalid e_phentsize %u\n", path, (unsigned)e_phentsize);
        fclose(fp);
        return ONE_EMU_ERROR;
    }

    int loaded = 0;
    for (uint16_t i = 0; i < e_phnum; i++) {
        uint8_t phdr[56];
        long pos = (long)(e_phoff + (uint64_t)i * e_phentsize);
        if (fseek(fp, pos, SEEK_SET) != 0 || fread(phdr, 1, sizeof(phdr), fp) != sizeof(phdr)) {
            fprintf(stderr, "one-emu: error: failed to read program header %u in '%s'\n", (unsigned)i, path);
            fclose(fp);
            return ONE_EMU_ERROR;
        }

        uint32_t p_type = rd32le(phdr + 0);
        if (p_type != PT_LOAD) {
            continue;
        }

        uint64_t p_offset = rd64le(phdr + 8);
        uint64_t p_paddr = rd64le(phdr + 24);
        uint64_t p_filesz = rd64le(phdr + 32);
        uint64_t p_memsz = rd64le(phdr + 40);

        if (p_filesz > p_memsz) {
            fprintf(stderr, "one-emu: error: segment %u has p_filesz > p_memsz in '%s'\n", (unsigned)i, path);
            fclose(fp);
            return ONE_EMU_ERROR;
        }

        /* Ensure entire segment fits in RAM. */
        if (p_paddr < e->ram_base || (p_paddr - e->ram_base) > e->ram_size ||
            p_memsz > e->ram_size - (p_paddr - e->ram_base)) {
            fprintf(stderr, "one-emu: error: PT_LOAD segment %u [0x%016llx, +0x%llx) outside RAM\n",
                    (unsigned)i, (unsigned long long)p_paddr, (unsigned long long)p_memsz);
            fclose(fp);
            return ONE_EMU_ERROR;
        }

        uint8_t *dst = e->ram + (p_paddr - e->ram_base);
        if (p_filesz > 0) {
            if (fseek(fp, (long)p_offset, SEEK_SET) != 0 || fread(dst, 1, (size_t)p_filesz, fp) != (size_t)p_filesz) {
                fprintf(stderr, "one-emu: error: failed to read segment %u data in '%s'\n", (unsigned)i, path);
                fclose(fp);
                return ONE_EMU_ERROR;
            }
        }
        if (p_memsz > p_filesz) {
            memset(dst + p_filesz, 0, (size_t)(p_memsz - p_filesz));
        }
        loaded++;
    }

    fclose(fp);

    if (loaded == 0) {
        fprintf(stderr, "one-emu: error: '%s' contains no PT_LOAD segments\n", path);
        return ONE_EMU_ERROR;
    }

    *entry = e_entry;
    return ONE_EMU_OK;
}
