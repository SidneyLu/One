// Lock-step difftest against one-emu and reuse of its peripherals (docs/spec/difftest.md §5).
// Built with `make -C arch/rtl DIFFTEST=1`, which links build/emu/libemu.a.
#include <cstring>

#include "testbench.h"

#ifdef ONE_DIFFTEST
#include "one_emu.h"

static one_emu_t *ref, *dev;
static Commit history[16];
static unsigned history_n;

static one_emu_config_t make_config(uint32_t flags) {
    one_emu_config_t cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.mem_base = tb.mem_base;
    cfg.mem_size = tb.mem_size;
    cfg.sve_vl = ONE_VLEN;
    cfg.flags = flags;
    cfg.disk_image = tb.disk.empty() ? nullptr : tb.disk.c_str();
    return cfg;
}

bool difftest_init() {
    one_emu_config_t cfg = make_config(ONE_EMU_F_NO_DEVICES);
    ref = one_emu_create(&cfg);
    if (!ref) {
        fprintf(stderr, "difftest: one_emu_create failed; is libemu implemented? (docs/labs/emu/emu-05.md)\n");
        return false;
    }
    if (one_emu_load(ref, tb.base, tb.image_data.data(), tb.image_data.size()) != ONE_EMU_OK) {
        fprintf(stderr, "difftest: one_emu_load failed\n");
        return false;
    }
    one_emu_reset(ref, tb.entry);
    return true;
}

static uint64_t current_sp(const a64_state_t &s) {
    unsigned el = (s.pstate >> 2) & 3, spsel = s.pstate & 1;
    return (el == 0 || !spsel) ? s.sp_el0 : s.sp_el1;
}

static void report(const char *what) {
    fprintf(stderr, "difftest: %s\nlast commits (oldest first):\n", what);
    unsigned n = history_n < 16 ? history_n : 16;
    for (unsigned i = history_n - n; i < history_n; i++) {
        const Commit &c = history[i % 16];
        fprintf(stderr, "  pc=%016llx insn=%08x nzcv=%x flags=%x\n", (unsigned long long)c.pc, c.insn, c.nzcv, c.flags);
    }
}

bool difftest_cycle(const std::vector<Commit> &commits) {
    a64_state_t s;
    for (const Commit &c : commits) {
        history[history_n++ % 16] = c;
        if (c.flags & ONE_COMMIT_IRQ)
            one_emu_raise_irq(ref, 0);
        one_emu_get_state(ref, &s);
        if (s.pc != c.pc) {
            char msg[128];
            snprintf(msg, sizeof msg, "PC mismatch: RTL %016llx, emu %016llx", (unsigned long long)c.pc,
                     (unsigned long long)s.pc);
            report(msg);
            return false;
        }
        if (c.insn == HLT_SEMIHOST) { // the reference does not execute semihosting calls
            s.pc += 4;
            s.x[0] = tb.read_gpr(0);
            one_emu_set_state(ref, &s);
            continue;
        }
        int st = one_emu_step(ref, 1);
        if (st < 0) {
            report("one_emu_step failed");
            return false;
        }
        if (c.flags & ONE_COMMIT_MMIO) { // device values only exist on the RTL side
            one_emu_get_state(ref, &s);
            for (int i = 0; i < 31; i++)
                s.x[i] = tb.read_gpr(i);
            one_emu_set_state(ref, &s);
        }
    }
    one_emu_get_state(ref, &s);
    char msg[256];
    for (int i = 0; i < 32; i++) {
        uint64_t rtl = tb.read_gpr(i), emu = i == 31 ? current_sp(s) : s.x[i];
        if (rtl != emu) {
            snprintf(msg, sizeof msg, "%s%d mismatch: RTL %016llx, emu %016llx", i == 31 ? "sp" : "x",
                     i == 31 ? 0 : i, (unsigned long long)rtl, (unsigned long long)emu);
            report(msg);
            return false;
        }
    }
    uint8_t nzcv = (uint8_t)(s.pstate >> 28);
    if (commits.back().nzcv != nzcv) {
        snprintf(msg, sizeof msg, "NZCV mismatch: RTL %x, emu %x", commits.back().nzcv, nzcv);
        report(msg);
        return false;
    }
    if (tb.vreg) {
        const uint8_t *v = static_cast<const uint8_t *>(tb.vreg);
        for (int i = 0; i < 32; i++)
            if (memcmp(v + i * (ONE_VLEN / 8), s.z[i], ONE_VLEN / 8) != 0) {
                snprintf(msg, sizeof msg, "z%d mismatch", i);
                report(msg);
                return false;
            }
    }
    return true;
}

bool emu_devices_init() {
    one_emu_config_t cfg = make_config(ONE_EMU_F_DEVICES_ONLY);
    dev = one_emu_create(&cfg);
    if (!dev)
        fprintf(stderr, "one-cpu-sim: one_emu_create (devices) failed; is libemu implemented? (docs/labs/emu/emu-05.md)\n");
    return dev != nullptr;
}

uint64_t emu_devices_mmio(uint64_t addr, int size, bool write, uint64_t data) {
    return one_emu_mmio(dev, addr, size, write, data);
}
bool emu_devices_irq() { return one_emu_irq_pending(dev) != 0; }
void emu_devices_ppi(int intid, int level) { one_emu_set_irq_line(dev, intid, level); }
void emu_devices_tick(uint64_t n) { one_emu_step(dev, n); }

#else // !ONE_DIFFTEST

static bool need_rebuild() {
    fprintf(stderr, "one-cpu-sim: difftest and one-emu peripherals need `make -C arch/rtl DIFFTEST=1`\n");
    return false;
}
bool difftest_init() { return need_rebuild(); }
bool difftest_cycle(const std::vector<Commit> &) { return true; }
bool emu_devices_init() { return need_rebuild(); }
uint64_t emu_devices_mmio(uint64_t, int, bool, uint64_t) { return 0; }
bool emu_devices_irq() { return false; }
void emu_devices_ppi(int, int) {}
void emu_devices_tick(uint64_t) {}

#endif
