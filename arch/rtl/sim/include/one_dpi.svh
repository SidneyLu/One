// one_dpi.svh: DPI-C functions provided by the one-cpu testbench (docs/spec/rtl-interface.md).
// Include it inside any module that needs them. ONE_VLEN is defined by the Makefile (VLEN=128|256).
`ifndef ONE_VLEN
`define ONE_VLEN 128
`endif

import "DPI-C" function longint unsigned one_reset_pc();

// RAM (0x4000_0000 and up): 8-byte aligned; mask bit i enables byte i
import "DPI-C" function longint unsigned one_pmem_read(input longint unsigned addr);
import "DPI-C" function void one_pmem_write(input longint unsigned addr, input longint unsigned data,
                                            input byte unsigned mask);

// Device space (below 0x4000_0000): size 1/2/4/8; every call has side effects
import "DPI-C" function longint unsigned one_mmio_read(input longint unsigned addr, input int size);
import "DPI-C" function void one_mmio_write(input longint unsigned addr, input int size,
                                            input longint unsigned data);

// Semihosting: call when executing HLT #0xF000, write the result to X0
import "DPI-C" function longint unsigned one_semihost(input longint unsigned op, input longint unsigned arg);

// One call per committed instruction, in program order.
// flags: bit0 = the instruction read device memory (MMIO), bit1 = an IRQ was taken before it
import "DPI-C" function void one_commit(input longint unsigned pc, input int unsigned insn,
                                        input byte unsigned nzcv, input byte unsigned flags);

// Register files for difftest and commit logs; call once from an initial block.
// gpr[31] is the current SP.
import "DPI-C" function void one_set_gpr_ptr(input logic [63:0] gpr []);
import "DPI-C" function void one_set_vreg_ptr(input logic [`ONE_VLEN-1:0] vreg []);
import "DPI-C" function void one_set_preg_ptr(input logic [`ONE_VLEN/8-1:0] preg []);

// Interrupts: the GIC lives in the testbench (one-emu's device models)
import "DPI-C" function bit one_irq_pending();
import "DPI-C" function void one_ppi_level(input int intid, input bit level);

// Only the placeholder top calls this
import "DPI-C" function void one_unimplemented();
