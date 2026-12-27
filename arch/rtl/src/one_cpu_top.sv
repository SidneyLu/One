// one_cpu_top: probe-ready top-level shell instantiating one_alu (rtl-01).
module one_cpu_top #(parameter int VLEN = 128) (
    input logic clk,
    input logic rst_n
);
`include "one_dpi.svh"

    logic [63:0] gpr [0:31];
    logic [63:0] alu_res;
    logic [3:0]  alu_nzcv;

    one_alu u_alu (
        .a    (64'd0),
        .b    (64'd0),
        .sf   (1'b1),
        .cin  (1'b0),
        .op   (4'd0),
        .res  (alu_res),
        .nzcv (alu_nzcv)
    );

    initial begin
        for (int i = 0; i < 32; i++) gpr[i] = 64'd0;
        one_set_gpr_ptr(gpr);
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            gpr[0] <= 64'd0;
        end else begin
            gpr[0] <= alu_res;
        end
    end
endmodule
