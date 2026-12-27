#include <stdio.h>
#include <string.h>

#include "emu_internal.h"

static int check_ram_range(one_emu_t *e, uint64_t paddr, size_t len, uint64_t *offset) {
    if (!e || !e->ram) {
        fprintf(stderr, "one-emu: error: memory not initialized\n");
        return -1;
    }
    if (paddr < e->ram_base) {
        fprintf(stderr, "one-emu: error: physical address 0x%016llx outside RAM [0x%016llx, 0x%016llx)\n",
                (unsigned long long)paddr, (unsigned long long)e->ram_base,
                (unsigned long long)(e->ram_base + e->ram_size));
        return -1;
    }
    uint64_t off = paddr - e->ram_base;
    if (off > e->ram_size || len > (size_t)(e->ram_size - off)) {
        fprintf(stderr, "one-emu: error: physical address 0x%016llx (len %zu) outside RAM [0x%016llx, 0x%016llx)\n",
                (unsigned long long)paddr, len, (unsigned long long)e->ram_base,
                (unsigned long long)(e->ram_base + e->ram_size));
        return -1;
    }
    *offset = off;
    return 0;
}

int one_emu_read_phys(one_emu_t *e, uint64_t paddr, void *buf, size_t len) {
    if (e && e->user_mode) {
        return emu_user_read(e, paddr, buf, len);
    }
    uint64_t off = 0;
    if (check_ram_range(e, paddr, len, &off) != 0) {
        return ONE_EMU_ERROR;
    }
    if (len > 0) {
        memcpy(buf, e->ram + off, len);
    }
    return ONE_EMU_OK;
}

int one_emu_write_phys(one_emu_t *e, uint64_t paddr, const void *buf, size_t len) {
    if (e && e->user_mode) {
        return emu_user_write(e, paddr, buf, len);
    }
    uint64_t off = 0;
    if (check_ram_range(e, paddr, len, &off) != 0) {
        return ONE_EMU_ERROR;
    }
    if (len > 0) {
        memcpy(e->ram + off, buf, len);
    }
    return ONE_EMU_OK;
}

int emu_mem_read8(one_emu_t *e, uint64_t paddr, uint8_t *out) {
    if (!e->user_mode && e->dev && emu_dev_is_mmio(paddr)) { *out = (uint8_t)emu_dev_mmio(e, paddr, 1, 0, 0); return ONE_EMU_OK; }
    return one_emu_read_phys(e, paddr, out, 1);
}

int emu_mem_read16(one_emu_t *e, uint64_t paddr, uint16_t *out) {
    if (!e->user_mode && e->dev && emu_dev_is_mmio(paddr)) { *out = (uint16_t)emu_dev_mmio(e, paddr, 2, 0, 0); return ONE_EMU_OK; }
    uint8_t b[2];
    if (one_emu_read_phys(e, paddr, b, 2) != ONE_EMU_OK) {
        return ONE_EMU_ERROR;
    }
    *out = (uint16_t)((uint16_t)b[0] | ((uint16_t)b[1] << 8));
    return ONE_EMU_OK;
}

int emu_mem_read32(one_emu_t *e, uint64_t paddr, uint32_t *out) {
    if (!e->user_mode && e->dev && emu_dev_is_mmio(paddr)) { *out = (uint32_t)emu_dev_mmio(e, paddr, 4, 0, 0); return ONE_EMU_OK; }
    uint8_t b[4];
    if (one_emu_read_phys(e, paddr, b, 4) != ONE_EMU_OK) {
        return ONE_EMU_ERROR;
    }
    *out = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return ONE_EMU_OK;
}

int emu_mem_read64(one_emu_t *e, uint64_t paddr, uint64_t *out) {
    if (!e->user_mode && e->dev && emu_dev_is_mmio(paddr)) { *out = emu_dev_mmio(e, paddr, 8, 0, 0); return ONE_EMU_OK; }
    uint8_t b[8];
    if (one_emu_read_phys(e, paddr, b, 8) != ONE_EMU_OK) {
        return ONE_EMU_ERROR;
    }
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v |= (uint64_t)b[i] << (i * 8);
    }
    *out = v;
    return ONE_EMU_OK;
}

int emu_mem_write8(one_emu_t *e, uint64_t paddr, uint8_t val) {
    if (!e->user_mode && e->dev && emu_dev_is_mmio(paddr)) { emu_dev_mmio(e, paddr, 1, 1, val); return ONE_EMU_OK; }
    return one_emu_write_phys(e, paddr, &val, 1);
}

int emu_mem_write16(one_emu_t *e, uint64_t paddr, uint16_t val) {
    if (!e->user_mode && e->dev && emu_dev_is_mmio(paddr)) { emu_dev_mmio(e, paddr, 2, 1, val); return ONE_EMU_OK; }
    uint8_t b[2] = {(uint8_t)val, (uint8_t)(val >> 8)};
    return one_emu_write_phys(e, paddr, b, 2);
}

int emu_mem_write32(one_emu_t *e, uint64_t paddr, uint32_t val) {
    if (!e->user_mode && e->dev && emu_dev_is_mmio(paddr)) { emu_dev_mmio(e, paddr, 4, 1, val); return ONE_EMU_OK; }
    uint8_t b[4] = {(uint8_t)val, (uint8_t)(val >> 8), (uint8_t)(val >> 16), (uint8_t)(val >> 24)};
    return one_emu_write_phys(e, paddr, b, 4);
}

int emu_mem_write64(one_emu_t *e, uint64_t paddr, uint64_t val) {
    if (!e->user_mode && e->dev && emu_dev_is_mmio(paddr)) { emu_dev_mmio(e, paddr, 8, 1, val); return ONE_EMU_OK; }
    uint8_t b[8];
    for (int i = 0; i < 8; i++) {
        b[i] = (uint8_t)(val >> (i * 8));
    }
    return one_emu_write_phys(e, paddr, b, 8);
}
