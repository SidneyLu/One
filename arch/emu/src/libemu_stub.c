/* libemu_stub.c: placeholder for the one_emu.h library so that the RTL testbench links
 * before you implement it (docs/labs/emu/emu-05.md). Delete this file when you do. */
#include <stdio.h>
#include <string.h>

#include "one_emu.h"

static void unimplemented(const char *fn) {
    fprintf(stderr, "libemu: %s: ONE_UNIMPLEMENTED (docs/labs/emu/emu-05.md)\n", fn);
}

const char *one_emu_version(void) { return "stub"; }

one_emu_t *one_emu_create(const one_emu_config_t *cfg) {
    (void)cfg;
    unimplemented(__func__);
    return NULL;
}

void one_emu_destroy(one_emu_t *e) { (void)e; }

int one_emu_load(one_emu_t *e, uint64_t paddr, const void *img, size_t len) {
    (void)e, (void)paddr, (void)img, (void)len;
    return ONE_EMU_UNIMPLEMENTED;
}

int one_emu_load_elf(one_emu_t *e, const char *path, uint64_t *entry) {
    (void)e, (void)path, (void)entry;
    return ONE_EMU_UNIMPLEMENTED;
}

void one_emu_reset(one_emu_t *e, uint64_t entry_pc) { (void)e, (void)entry_pc; }

int one_emu_step(one_emu_t *e, uint64_t n) {
    (void)e, (void)n;
    return ONE_EMU_UNIMPLEMENTED;
}

int one_emu_exit_code(one_emu_t *e) {
    (void)e;
    return -1;
}

void one_emu_get_state(one_emu_t *e, a64_state_t *out) {
    (void)e;
    memset(out, 0, sizeof(*out));
}

void one_emu_set_state(one_emu_t *e, const a64_state_t *in) { (void)e, (void)in; }

int one_emu_read_phys(one_emu_t *e, uint64_t paddr, void *buf, size_t len) {
    (void)e, (void)paddr, (void)buf, (void)len;
    return ONE_EMU_UNIMPLEMENTED;
}

int one_emu_write_phys(one_emu_t *e, uint64_t paddr, const void *buf, size_t len) {
    (void)e, (void)paddr, (void)buf, (void)len;
    return ONE_EMU_UNIMPLEMENTED;
}

void one_emu_raise_irq(one_emu_t *e, int intid) { (void)e, (void)intid; }

uint64_t one_emu_mmio(one_emu_t *e, uint64_t paddr, int size, int is_write, uint64_t wdata) {
    (void)e, (void)paddr, (void)size, (void)is_write, (void)wdata;
    return 0;
}

void one_emu_set_irq_line(one_emu_t *e, int intid, int level) { (void)e, (void)intid, (void)level; }

int one_emu_irq_pending(one_emu_t *e) {
    (void)e;
    return 0;
}
