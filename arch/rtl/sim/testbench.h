// Shared state of the one-cpu testbench (docs/spec/rtl-interface.md).
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

enum { ONE_COMMIT_MMIO = 1, ONE_COMMIT_IRQ = 2 };
constexpr uint32_t HLT_SEMIHOST = 0xd45e0000;
constexpr uint64_t UART_BASE = 0x09000000;

struct Commit {
    uint64_t pc;
    uint32_t insn;
    uint8_t nzcv, flags;
};

struct Testbench {
    // options
    std::string image, wave, trace_commit, disk;
    uint64_t base = 0x40080000, entry = 0, max_cycles = 50000000, watchdog = 1000000;
    uint64_t mem_base = 0x40000000, mem_size = 128ull << 20;
    bool perf = false, probe = false, difftest = false, emu_devices = false;
    // state
    uint8_t *ram = nullptr;
    std::vector<uint8_t> image_data;
    uint64_t cycles = 0, instret = 0, last_commit_cycle = 0;
    bool finished = false, unimplemented = false;
    int exit_code = 0;
    std::vector<Commit> pending;
    void *gpr = nullptr, *vreg = nullptr, *preg = nullptr; // register files registered by the RTL
    uint64_t shadow_gpr[32] = {};
    uint8_t shadow_nzcv = 0x4; // reset PSTATE has Z set
    FILE *commit_log = nullptr;

    void finish(int code) {
        if (!finished) {
            finished = true;
            exit_code = code;
        }
    }
    uint64_t read_gpr(int i) const { return gpr ? static_cast<const uint64_t *>(gpr)[i] : 0; }
    bool ram_ok(uint64_t addr, uint64_t len) const {
        return addr >= mem_base && addr + len <= mem_base + mem_size;
    }
};

extern Testbench tb;

// difftest.cpp: lock step with libemu and peripheral reuse (needs DIFFTEST=1)
bool difftest_init();
bool difftest_cycle(const std::vector<Commit> &commits); // false on mismatch
bool emu_devices_init();
uint64_t emu_devices_mmio(uint64_t addr, int size, bool write, uint64_t data);
bool emu_devices_irq();
void emu_devices_ppi(int intid, int level);
void emu_devices_tick(uint64_t n);
