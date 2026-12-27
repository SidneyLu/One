/*
 * one_emu.h - library interface of one-emu (contract; see docs/spec/difftest.md).
 *
 * You implement these functions under arch/emu/src/. The RTL testbench links
 * libemu.a and uses two instances:
 *   - a reference instance (ONE_EMU_F_NO_DEVICES) stepped in lock step with the
 *     RTL CPU and compared after every committed instruction;
 *   - a device instance (ONE_EMU_F_DEVICES_ONLY) whose UART/GIC/virtio models
 *     serve the RTL's MMIO accesses through one_emu_mmio().
 * Until you implement it, src/libemu_stub.c returns ONE_EMU_UNIMPLEMENTED.
 */
#ifndef ONE_EMU_H
#define ONE_EMU_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ONE_EMU_API_VERSION 1
#define ONE_EMU_MAX_VL_BYTES 256 /* 2048-bit SVE */

typedef struct one_emu one_emu_t;

typedef struct {
    uint64_t mem_base;      /* physical base of RAM, normally 0x40000000 */
    uint64_t mem_size;      /* RAM size in bytes, normally 128 MiB */
    uint32_t sve_vl;        /* maximum SVE vector length in bits: 128, 256, ..., 2048 */
    uint32_t flags;         /* ONE_EMU_F_* */
    const char *disk_image; /* virtio-blk backing file, or NULL */
    const char *net;        /* network backend, same syntax as --net, or NULL */
} one_emu_config_t;

#define ONE_EMU_F_SEMIHOSTING  (1u << 0) /* service HLT #0xF000 */
#define ONE_EMU_F_NO_DEVICES   (1u << 1) /* CPU and RAM only (difftest reference) */
#define ONE_EMU_F_DEVICES_ONLY (1u << 2) /* devices only (peripherals for the RTL) */

/* Architectural state compared by the difftest. */
typedef struct {
    uint64_t x[31]; /* X0..X30 */
    uint64_t sp_el0, sp_el1;
    uint64_t pc;
    uint32_t pstate;   /* SPSR layout: NZCV [31:28], DAIF [9:6], M[3:0] (EL and SP select) */
    uint32_t vl_bytes; /* effective SVE vector length */
    uint32_t fpcr, fpsr;
    uint8_t z[32][ONE_EMU_MAX_VL_BYTES]; /* Z0..Z31; Vn is the low 16 bytes of Zn */
    uint8_t p[16][ONE_EMU_MAX_VL_BYTES / 8];
    uint8_t ffr[ONE_EMU_MAX_VL_BYTES / 8];
    uint64_t sctlr_el1, tcr_el1, ttbr0_el1, ttbr1_el1, mair_el1, vbar_el1;
    uint64_t elr_el1, spsr_el1, esr_el1, far_el1, cpacr_el1, zcr_el1;
    uint64_t tpidr_el0, tpidrro_el0, tpidr_el1, cntp_ctl_el0, cntp_cval_el0;
} a64_state_t;

enum {
    ONE_EMU_OK = 0,
    ONE_EMU_HALTED = 1, /* semihosting SYS_EXIT or PSCI SYSTEM_OFF: see one_emu_exit_code() */
    ONE_EMU_ERROR = -1,
    ONE_EMU_UNIMPLEMENTED = -99,
};

const char *one_emu_version(void);
one_emu_t *one_emu_create(const one_emu_config_t *cfg);
void one_emu_destroy(one_emu_t *e);

/* Loading and reset. Reset state follows docs/spec/platform.md: EL1h, MMU off, DAIF masked. */
int one_emu_load(one_emu_t *e, uint64_t paddr, const void *img, size_t len);
int one_emu_load_elf(one_emu_t *e, const char *path, uint64_t *entry);
void one_emu_reset(one_emu_t *e, uint64_t entry_pc);

/* Execute up to n instructions (DEVICES_ONLY: advance device time by n instruction slots). */
int one_emu_step(one_emu_t *e, uint64_t n);
int one_emu_exit_code(one_emu_t *e);

void one_emu_get_state(one_emu_t *e, a64_state_t *out);
void one_emu_set_state(one_emu_t *e, const a64_state_t *in);
int one_emu_read_phys(one_emu_t *e, uint64_t paddr, void *buf, size_t len);
int one_emu_write_phys(one_emu_t *e, uint64_t paddr, const void *buf, size_t len);

/* Difftest synchronisation: take an IRQ exception before the next instruction. */
void one_emu_raise_irq(one_emu_t *e, int intid);

/* Peripheral access for the RTL testbench. */
uint64_t one_emu_mmio(one_emu_t *e, uint64_t paddr, int size, int is_write, uint64_t wdata);
void one_emu_set_irq_line(one_emu_t *e, int intid, int level); /* e.g. the RTL timer PPI 30 */
int one_emu_irq_pending(one_emu_t *e);                          /* GIC IRQ output to the CPU */

#ifdef __cplusplus
}
#endif

#endif /* ONE_EMU_H */
