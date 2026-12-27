// rtl-05: 5-stage pipeline hazard detection, forwarding unit and flush control.
module one_pipe_ctrl (
    // EX stage source registers
    input  logic [4:0] ex_rn,
    input  logic [4:0] ex_rm,
    input  logic       ex_uses_rn,
    input  logic       ex_uses_rm,
    input  logic       ex_uses_nzcv,

    // MEM stage destination
    input  logic       mem_reg_wen,
    input  logic [4:0] mem_rd,
    input  logic       mem_is_load,
    input  logic       mem_nzcv_wen,

    // WB stage destination
    input  logic       wb_reg_wen,
    input  logic [4:0] wb_rd,
    input  logic       wb_nzcv_wen,

    // ID stage source registers (for load-use stall)
    input  logic [4:0] id_rn,
    input  logic [4:0] id_rm,
    input  logic       ex_is_load,
    input  logic [4:0] ex_rd,

    // Multi-cycle div and branch resolution
    input  logic       div_busy,
    input  logic       ex_branch_taken,
    input  logic       ex_mispredict,

    // Outputs: 00 = regfile, 01 = WB, 10 = MEM
    output logic [1:0] fwd_a,
    output logic [1:0] fwd_b,
    output logic [1:0] fwd_nzcv,
    output logic       stall_if,
    output logic       stall_id,
    output logic       flush_id,
    output logic       flush_ex
);
    always_comb begin
        fwd_a = 2'b00;
        fwd_b = 2'b00;
        fwd_nzcv = 2'b00;

        if (ex_uses_rn && ex_rn != 5'd31) begin
            if (mem_reg_wen && !mem_is_load && mem_rd == ex_rn)
                fwd_a = 2'b10;
            else if (wb_reg_wen && wb_rd == ex_rn)
                fwd_a = 2'b01;
        end

        if (ex_uses_rm && ex_rm != 5'd31) begin
            if (mem_reg_wen && !mem_is_load && mem_rd == ex_rm)
                fwd_b = 2'b10;
            else if (wb_reg_wen && wb_rd == ex_rm)
                fwd_b = 2'b01;
        end

        if (ex_uses_nzcv) begin
            if (mem_nzcv_wen)
                fwd_nzcv = 2'b10;
            else if (wb_nzcv_wen)
                fwd_nzcv = 2'b01;
        end

        // Load-use hazard detection
        logic load_use;
        load_use = ex_is_load && (ex_rd != 5'd31) && (ex_rd == id_rn || ex_rd == id_rm);

        stall_if = div_busy || load_use;
        stall_id = div_busy || load_use;
        flush_ex = (ex_branch_taken && ex_mispredict) || (!div_busy && load_use);
        flush_id = (ex_branch_taken && ex_mispredict);
    end
endmodule
