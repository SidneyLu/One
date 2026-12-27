#ifndef ONE_EMU_INTERNAL_H
#define ONE_EMU_INTERNAL_H

#include <stdio.h>

#include "one_emu.h"

#define ONE_EMU_DEFAULT_MEM_BASE 0x40000000ULL
#define ONE_EMU_DEFAULT_MEM_SIZE (128ULL * 1024 * 1024)
#define ONE_EMU_MAX_MEM_SIZE     (1024ULL * 1024 * 1024)

/* Platform reset PSTATE: EL1h (0x5), DAIF masked (0x3c0), Z=1 (0x40000000). */
#define ONE_EMU_RESET_PSTATE 0x400003c5u

struct one_emu {
    one_emu_config_t cfg;
    uint8_t *ram;
    uint64_t ram_base;
    uint64_t ram_size;
    a64_state_t st;
    int halted;
    int exit_code;
    int error;
    uint64_t insn_count;
    FILE *trace_fp;
    int excl_valid;
    uint64_t excl_addr;
    unsigned excl_size;
    int itrace;
    int ftrace;
    int user_mode;
    int exc_taken;
    uint64_t exc_next_pc;
    int in_wfi;
    uint64_t contextidr_el1;
    uint64_t par_el1;
    uint64_t cntkctl_el1;
    uint64_t cntv_ctl_el0;
    uint64_t cntv_cval_el0;
    uint64_t cntpct;
    int pending_irq_flag;
    void *dbg;  /* opaque emu_dbg_t* */
    void *user; /* opaque emu_user_t* */
    void *dev;  /* opaque emu_dev_t* */
    void *perf; /* opaque emu_perf_t* */
};

/* Memory helpers (mem.c). Return 0 on success, -1 on fault. */
int emu_mem_read8(one_emu_t *e, uint64_t paddr, uint8_t *out);
int emu_mem_read16(one_emu_t *e, uint64_t paddr, uint16_t *out);
int emu_mem_read32(one_emu_t *e, uint64_t paddr, uint32_t *out);
int emu_mem_read64(one_emu_t *e, uint64_t paddr, uint64_t *out);

int emu_mem_write8(one_emu_t *e, uint64_t paddr, uint8_t val);
int emu_mem_write16(one_emu_t *e, uint64_t paddr, uint16_t val);
int emu_mem_write32(one_emu_t *e, uint64_t paddr, uint32_t val);
int emu_mem_write64(one_emu_t *e, uint64_t paddr, uint64_t val);

/* Trace and debug controls (cpu.c, dbg.c). */
void emu_set_trace(one_emu_t *e, FILE *fp);
void emu_set_itrace(one_emu_t *e, int enable);
void emu_set_ftrace(one_emu_t *e, int enable);

int emu_dbg_load_syms(one_emu_t *e, const char *elf_path);
void emu_dbg_free(one_emu_t *e);
void emu_dbg_ftrace_call(one_emu_t *e, uint64_t pc, uint64_t target);
void emu_dbg_ftrace_ret(one_emu_t *e, uint64_t pc, uint64_t target);
int emu_dbg_repl(one_emu_t *e);
int emu_gdb_serve(one_emu_t *e, const char *spec);

/* User-mode Linux emulation (user.c). */
int emu_user_init(one_emu_t *e, const char *elf_path, int argc, char **argv, uint64_t *entry_pc, uint64_t *init_sp);
void emu_user_free(one_emu_t *e);
int emu_user_read(one_emu_t *e, uint64_t addr, void *buf, size_t len);
int emu_user_write(one_emu_t *e, uint64_t addr, const void *buf, size_t len);
int emu_user_syscall(one_emu_t *e);

/* System registers & exceptions (sys.c). */
void emu_take_exception(one_emu_t *e, uint32_t ec, uint32_t iss, uint64_t ret_pc, uint64_t far, int is_irq);
int emu_exec_sys(one_emu_t *e, uint64_t pc, uint32_t insn, uint64_t *next_pc);
int emu_check_cpacr_trap(one_emu_t *e, uint64_t pc, uint32_t insn);

/* Platform devices: GICv2, PL011 UART, virtio-mmio (dev.c). */
int emu_dev_init(one_emu_t *e);
void emu_dev_free(one_emu_t *e);
int emu_dev_attach_disk(one_emu_t *e, const char *path);
int emu_dev_attach_net(one_emu_t *e, const char *spec, const char *pcap_path);
int emu_dev_enable_gui(one_emu_t *e, int enable);
void emu_dev_poll_gui(one_emu_t *e, int *should_quit);
int emu_dev_is_mmio(uint64_t paddr);
uint64_t emu_dev_mmio(one_emu_t *e, uint64_t paddr, int size, int is_write, uint64_t wdata);
void emu_dev_set_irq(one_emu_t *e, int intid, int level);
void emu_dev_update_timers(one_emu_t *e);
int emu_dev_irq_pending(one_emu_t *e);

/* MMU Stage 1 VMSAv8-64 translation (mmu.c). */
void emu_tlb_flush(void);
int emu_mmu_translate(one_emu_t *e, uint64_t va, int acc, unsigned el, uint64_t *pa_out, uint32_t *fsc_out);
int emu_mmu_translate_attr(one_emu_t *e, uint64_t va, int acc, unsigned el, uint64_t *pa_out, uint32_t *fsc_out, uint8_t *attr_out);

/* Scalar FP & FP/SIMD load/store (fp.c). */
int emu_exec_fp_ldst(one_emu_t *e, uint32_t insn);
int emu_exec_fp_scalar(one_emu_t *e, uint64_t pc, uint32_t insn);

/* NEON / Advanced SIMD (neon.c) and SVE2 (sve.c). */
int emu_exec_neon(one_emu_t *e, uint32_t insn);
int emu_exec_sve(one_emu_t *e, uint32_t insn);

/* Performance model: cache, branch predictor, pipeline timing (perf.c). */
void emu_perf_enable(one_emu_t *e);
int emu_perf_config_cache(one_emu_t *e, const char *spec);
int emu_perf_config_bp(one_emu_t *e, const char *spec);
void emu_perf_dmem(one_emu_t *e, uint64_t paddr, int is_write);
void emu_perf_branch(one_emu_t *e, uint64_t pc, int taken);
void emu_perf_report(one_emu_t *e, FILE *fp);
void emu_perf_free(one_emu_t *e);

#endif /* ONE_EMU_INTERNAL_H */
