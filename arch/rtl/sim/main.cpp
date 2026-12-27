// one-cpu-sim: Verilator testbench for one_cpu_top (docs/spec/rtl-interface.md, tool-cli.md §10).
#include <cstdlib>
#include <cstring>
#include <memory>

#include "Vone_cpu_top.h"
#include "Vone_cpu_top__Dpi.h"
#include "testbench.h"
#include "verilated.h"
#include "verilated_dpi.h"
#ifdef ONE_TRACE
#include "verilated_fst_c.h"
#endif

Testbench tb;

static bool read_ram(uint64_t addr, void *buf, size_t n) {
    if (!tb.ram_ok(addr, n))
        return false;
    memcpy(buf, tb.ram + (addr - tb.mem_base), n);
    return true;
}

// ---------------------------------------------------------------- DPI-C
extern "C" {

unsigned long long one_reset_pc() { return tb.entry; }

unsigned long long one_pmem_read(unsigned long long addr) {
    uint64_t v = 0;
    addr &= ~7ull;
    if (!read_ram(addr, &v, 8)) {
        fprintf(stderr, "one-cpu-sim: pmem read outside RAM: 0x%llx (cycle %llu)\n", addr,
                (unsigned long long)tb.cycles);
        tb.finish(1);
    }
    return v;
}

void one_pmem_write(unsigned long long addr, unsigned long long data, unsigned char mask) {
    addr &= ~7ull;
    if (!tb.ram_ok(addr, 8)) {
        fprintf(stderr, "one-cpu-sim: pmem write outside RAM: 0x%llx (cycle %llu)\n", addr,
                (unsigned long long)tb.cycles);
        tb.finish(1);
        return;
    }
    uint8_t *p = tb.ram + (addr - tb.mem_base);
    for (int i = 0; i < 8; i++)
        if (mask >> i & 1)
            p[i] = (uint8_t)(data >> (8 * i));
}

unsigned long long one_mmio_read(unsigned long long addr, int size) {
    if (tb.emu_devices)
        return emu_devices_mmio(addr, size, false, 0);
    if (addr == UART_BASE + 0x18)
        return 0x90; // PL011 FR: TX FIFO empty, RX FIFO empty
    return 0;
}

void one_mmio_write(unsigned long long addr, int size, unsigned long long data) {
    if (tb.emu_devices) {
        emu_devices_mmio(addr, size, true, data);
        return;
    }
    if (addr == UART_BASE)
        fputc((int)(data & 0xff), stdout);
}

unsigned long long one_semihost(unsigned long long op, unsigned long long arg) {
    switch (op) {
    case 0x03: { // SYS_WRITEC
        char c;
        if (read_ram(arg, &c, 1))
            fputc(c, stdout);
        return 0;
    }
    case 0x04: // SYS_WRITE0
        for (uint64_t a = arg;; a++) {
            char c;
            if (!read_ram(a, &c, 1) || !c)
                break;
            fputc(c, stdout);
        }
        return 0;
    case 0x18:   // SYS_EXIT
    case 0x20: { // SYS_EXIT_EXTENDED
        uint64_t blk[2] = {0, 0};
        read_ram(arg, blk, sizeof blk);
        tb.finish(blk[0] == 0x20026 ? (int)blk[1] : 1);
        return 0;
    }
    default:
        fprintf(stderr, "one-cpu-sim: unsupported semihosting operation 0x%llx\n", op);
        return ~0ull;
    }
}

void one_commit(unsigned long long pc, unsigned int insn, unsigned char nzcv, unsigned char flags) {
    tb.pending.push_back({pc, insn, nzcv, flags});
}

void one_set_gpr_ptr(const svOpenArrayHandle h) { tb.gpr = static_cast<VerilatedDpiOpenVar *>(h)->datap(); }
void one_set_vreg_ptr(const svOpenArrayHandle h) { tb.vreg = static_cast<VerilatedDpiOpenVar *>(h)->datap(); }
void one_set_preg_ptr(const svOpenArrayHandle h) { tb.preg = static_cast<VerilatedDpiOpenVar *>(h)->datap(); }

svBit one_irq_pending() { return tb.emu_devices ? emu_devices_irq() : 0; }

void one_ppi_level(int intid, svBit level) {
    if (tb.emu_devices)
        emu_devices_ppi(intid, level);
}

void one_unimplemented() { tb.unimplemented = true; }

} // extern "C"

// ---------------------------------------------------------------- commits
static void log_commits(const std::vector<Commit> &commits) {
    for (size_t k = 0; k < commits.size(); k++) {
        const Commit &c = commits[k];
        fprintf(tb.commit_log, "%016llx %08x", (unsigned long long)c.pc, c.insn);
        if (k + 1 == commits.size()) { // the register file shows the state after the whole cycle
            for (int i = 0; i < 32; i++) {
                uint64_t v = tb.read_gpr(i);
                if (v != tb.shadow_gpr[i]) {
                    if (i == 31)
                        fprintf(tb.commit_log, " sp=%016llx", (unsigned long long)v);
                    else
                        fprintf(tb.commit_log, " x%d=%016llx", i, (unsigned long long)v);
                    tb.shadow_gpr[i] = v;
                }
            }
            if (c.nzcv != tb.shadow_nzcv) {
                fprintf(tb.commit_log, " nzcv=%x", c.nzcv);
                tb.shadow_nzcv = c.nzcv;
            }
        }
        fputc('\n', tb.commit_log);
    }
}

// ---------------------------------------------------------------- main
static void usage() {
    fprintf(stderr,
            "usage: one-cpu-sim IMAGE.bin [--base ADDR] [--entry ADDR] [--mem SIZE_MB] [--max-cycles N]\n"
            "                   [--watchdog N] [--difftest] [--emu-devices] [--disk IMG] [--wave FILE.fst]\n"
            "                   [--trace-commit FILE] [--perf] [--probe] [--version]\n");
}

static bool parse_args(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> const char * {
            if (i + 1 >= argc) {
                fprintf(stderr, "one-cpu-sim: %s needs a value\n", a.c_str());
                exit(2);
            }
            return argv[++i];
        };
        if (a == "--version") {
            printf("one-cpu-sim version 1 (testbench, VLEN=%d)\n", ONE_VLEN);
            exit(0);
        } else if (a == "--base") tb.base = strtoull(next(), nullptr, 0);
        else if (a == "--entry") tb.entry = strtoull(next(), nullptr, 0);
        else if (a == "--mem") tb.mem_size = strtoull(next(), nullptr, 0) << 20;
        else if (a == "--max-cycles") tb.max_cycles = strtoull(next(), nullptr, 0);
        else if (a == "--watchdog") tb.watchdog = strtoull(next(), nullptr, 0);
        else if (a == "--difftest") tb.difftest = true;
        else if (a == "--emu-devices") tb.emu_devices = true;
        else if (a == "--disk") tb.disk = next(), tb.emu_devices = true;
        else if (a == "--wave") tb.wave = next();
        else if (a == "--trace-commit") tb.trace_commit = next();
        else if (a == "--perf") tb.perf = true;
        else if (a == "--probe") tb.probe = true;
        else if (a == "-h" || a == "--help") {
            usage();
            exit(0);
        } else if (a[0] == '-') {
            fprintf(stderr, "one-cpu-sim: unknown option %s\n", a.c_str());
            usage();
            return false;
        } else tb.image = a;
    }
    if (tb.image.empty() && !tb.probe) {
        usage();
        return false;
    }
    if (!tb.entry)
        tb.entry = tb.base;
    return true;
}

static bool load_image() {
    tb.ram = static_cast<uint8_t *>(calloc(1, tb.mem_size));
    if (!tb.ram) {
        perror("one-cpu-sim: RAM");
        return false;
    }
    if (tb.image.empty())
        return true;
    FILE *f = fopen(tb.image.c_str(), "rb");
    if (!f) {
        perror(tb.image.c_str());
        return false;
    }
    fseek(f, 0, SEEK_END);
    tb.image_data.resize(ftell(f));
    fseek(f, 0, SEEK_SET);
    size_t n = fread(tb.image_data.data(), 1, tb.image_data.size(), f);
    fclose(f);
    if (n != tb.image_data.size() || !tb.ram_ok(tb.base, n)) {
        fprintf(stderr, "one-cpu-sim: image does not fit in RAM at 0x%llx\n", (unsigned long long)tb.base);
        return false;
    }
    memcpy(tb.ram + (tb.base - tb.mem_base), tb.image_data.data(), n);
    return true;
}

int main(int argc, char **argv) {
    if (!parse_args(argc, argv) || !load_image())
        return 2;
#if defined(VERILATOR_VERSION_INTEGER) && VERILATOR_VERSION_INTEGER >= 4200000
    auto ctx = std::make_unique<VerilatedContext>();
    ctx->commandArgs(argc, argv);
    auto top = std::make_unique<Vone_cpu_top>(ctx.get());
#else
    Verilated::commandArgs(argc, argv);
    auto top = std::make_unique<Vone_cpu_top>();
    vluint64_t sim_time = 0;
#endif
#ifdef ONE_TRACE
    std::unique_ptr<VerilatedFstC> tfp;
    if (!tb.wave.empty()) {
#if defined(VERILATOR_VERSION_INTEGER) && VERILATOR_VERSION_INTEGER >= 4200000
        ctx->traceEverOn(true);
#else
        Verilated::traceEverOn(true);
#endif
        tfp = std::make_unique<VerilatedFstC>();
        top->trace(tfp.get(), 99);
        tfp->open(tb.wave.c_str());
    }
#else
    if (!tb.wave.empty())
        fprintf(stderr, "one-cpu-sim: rebuild with `make -C arch/rtl TRACE=1` for waveforms\n");
#endif
    if (!tb.trace_commit.empty() && !(tb.commit_log = fopen(tb.trace_commit.c_str(), "w"))) {
        perror(tb.trace_commit.c_str());
        return 2;
    }
    if (tb.emu_devices && !emu_devices_init())
        return 2;

    auto tick = [&](int rst_n) {
        top->rst_n = rst_n;
        top->clk = 0;
        top->eval();
#ifdef ONE_TRACE
#if defined(VERILATOR_VERSION_INTEGER) && VERILATOR_VERSION_INTEGER >= 4200000
        if (tfp) tfp->dump(ctx->time());
#else
        if (tfp) tfp->dump(sim_time);
#endif
#endif
#if defined(VERILATOR_VERSION_INTEGER) && VERILATOR_VERSION_INTEGER >= 4200000
        ctx->timeInc(1);
#else
        sim_time++;
#endif
        top->clk = 1;
        top->eval();
#ifdef ONE_TRACE
#if defined(VERILATOR_VERSION_INTEGER) && VERILATOR_VERSION_INTEGER >= 4200000
        if (tfp) tfp->dump(ctx->time());
#else
        if (tfp) tfp->dump(sim_time);
#endif
#endif
#if defined(VERILATOR_VERSION_INTEGER) && VERILATOR_VERSION_INTEGER >= 4200000
        ctx->timeInc(1);
#else
        sim_time++;
#endif
    };

    for (int i = 0; i < 10; i++)
        tick(0);
    tb.pending.clear();
    if (tb.unimplemented) {
        fprintf(stderr, "one-cpu-sim: ONE_UNIMPLEMENTED (arch/rtl/src is still the placeholder, see docs/labs/rtl/rtl-01.md)\n");
        return 99;
    }
    if (tb.probe)
        return 0;
    if (tb.difftest && !difftest_init())
        return 2;
    while (!tb.finished && tb.cycles < tb.max_cycles) {
        tick(1);
        tb.cycles++;
        if (!tb.pending.empty()) {
            tb.instret += tb.pending.size();
            tb.last_commit_cycle = tb.cycles;
            if (tb.commit_log)
                log_commits(tb.pending);
            if (tb.difftest && !difftest_cycle(tb.pending))
                tb.finish(3);
            tb.pending.clear();
        } else if (tb.cycles - tb.last_commit_cycle > tb.watchdog) {
            fprintf(stderr, "one-cpu-sim: no instruction committed for %llu cycles\n", (unsigned long long)tb.watchdog);
            tb.finish(124);
        }
        if (tb.emu_devices)
            emu_devices_tick(1);
    }
    if (!tb.finished) {
        fprintf(stderr, "one-cpu-sim: timeout after %llu cycles\n", (unsigned long long)tb.cycles);
        tb.exit_code = 124;
    }
    fflush(stdout);
    if (tb.perf)
        fprintf(stderr, "cycles %llu  instructions %llu  IPC %.3f\n", (unsigned long long)tb.cycles,
                (unsigned long long)tb.instret, tb.cycles ? (double)tb.instret / tb.cycles : 0.0);
    top->final();
#ifdef ONE_TRACE
    if (tfp) tfp->close();
#endif
    if (tb.commit_log)
        fclose(tb.commit_log);
    return tb.exit_code;
}
