// Testbench self-test: NOT a CPU. A small state machine that exercises the DPI-C plumbing
// (RAM, UART, semihosting, commits, register-file view) so the testbench can be checked
// before any RTL exists. Built by tests/infra/rtl_harness.py with RTL_DIR=sim/selftest.
module one_cpu_top #(parameter int VLEN = 128) (
    input logic clk,
    input logic rst_n
);
`include "one_dpi.svh"

    localparam logic [63:0] PASS_STR = 64'h0000_000A_5353_4150; // "PASS\n\0"
    logic [63:0] gpr [0:31];
    logic [63:0] base, pc;
    logic [3:0]  state;

    initial begin
        for (int i = 0; i < 32; i++) gpr[i] = '0;
        one_set_gpr_ptr(gpr);
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            state <= '0;
            pc    <= one_reset_pc();
            base  <= one_reset_pc() + 64'h1000;
        end else begin
            state <= state + 1;
            pc    <= pc + 4;
            case (state)
                4'd0: begin one_mmio_write(64'h0900_0000, 1, 64'h55); gpr[2] <= 64'h1234; end // 'U'
                4'd1: one_mmio_write(64'h0900_0000, 1, 64'h0A);
                4'd2: one_pmem_write(base, PASS_STR, 8'hFF);
                4'd3: if (one_pmem_read(base) != PASS_STR) $display("selftest: RAM read-back mismatch");
                4'd4: gpr[0] <= one_semihost(64'h4, base);                    // SYS_WRITE0
                4'd5: one_pmem_write(base + 8, 64'h20026, 8'hFF);
                4'd6: one_pmem_write(base + 16, 64'h0, 8'hFF);
                4'd7: gpr[0] <= one_semihost(64'h18, base + 8);               // SYS_EXIT(0)
                default: ;
            endcase
            one_commit(pc, 32'hd503201f, 8'h4, 8'h0);
        end
    end
endmodule
