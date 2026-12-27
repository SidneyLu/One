// rtl-06: Branch predictor with direct-mapped BTB, gshare PHT and 16-entry RAS.
module one_bp #(
    parameter int BTB_ENTRIES = 64,
    parameter int GHR_BITS    = 10,
    parameter int RAS_DEPTH   = 16
) (
    input  logic        clk,
    input  logic        rst_n,

    // Fetch prediction interface
    input  logic [63:0] fetch_pc,
    output logic        pred_taken,
    output logic [63:0] pred_target,

    // Resolve / update interface (EX stage)
    input  logic        upd_valid,
    input  logic [63:0] upd_pc,
    input  logic        upd_taken,
    input  logic [63:0] upd_target,
    input  logic        upd_is_call,
    input  logic        upd_is_ret,
    input  logic        upd_mispredict
);
    localparam int BTB_BITS = $clog2(BTB_ENTRIES);
    localparam int PHT_SIZE = (1 << GHR_BITS);

    logic        btb_valid  [BTB_ENTRIES-1:0];
    logic [63:0] btb_tag    [BTB_ENTRIES-1:0];
    logic [63:0] btb_target [BTB_ENTRIES-1:0];
    logic        btb_is_ret [BTB_ENTRIES-1:0];

    logic [1:0]  pht        [PHT_SIZE-1:0];
    logic [GHR_BITS-1:0] ghr;

    logic [63:0] ras        [RAS_DEPTH-1:0];
    logic [$clog2(RAS_DEPTH)-1:0] ras_sp;

    logic [BTB_BITS-1:0] f_btb_idx;
    logic [GHR_BITS-1:0] f_pht_idx;
    logic [BTB_BITS-1:0] u_btb_idx;
    logic [GHR_BITS-1:0] u_pht_idx;

    always_comb begin
        f_btb_idx = fetch_pc[BTB_BITS+1:2];
        f_pht_idx = fetch_pc[GHR_BITS+1:2] ^ ghr;
        u_btb_idx = upd_pc[BTB_BITS+1:2];
        u_pht_idx = upd_pc[GHR_BITS+1:2] ^ ghr;

        pred_taken  = 1'b0;
        pred_target = fetch_pc + 64'd4;
        if (btb_valid[f_btb_idx] && btb_tag[f_btb_idx] == fetch_pc) begin
            if (btb_is_ret[f_btb_idx]) begin
                pred_taken  = 1'b1;
                pred_target = ras[ras_sp - 1'b1];
            end else if (pht[f_pht_idx][1]) begin
                pred_taken  = 1'b1;
                pred_target = btb_target[f_btb_idx];
            end
        end
    end

    integer i;
    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            ghr    <= '0;
            ras_sp <= '0;
            for (i = 0; i < BTB_ENTRIES; i = i + 1) begin
                btb_valid[i]  <= 1'b0;
                btb_tag[i]    <= 64'd0;
                btb_target[i] <= 64'd0;
                btb_is_ret[i] <= 1'b0;
            end
            for (i = 0; i < PHT_SIZE; i = i + 1) begin
                pht[i] <= 2'b10; // weakly taken
            end
            for (i = 0; i < RAS_DEPTH; i = i + 1) begin
                ras[i] <= 64'd0;
            end
        end else if (upd_valid) begin
            btb_valid[u_btb_idx]  <= 1'b1;
            btb_tag[u_btb_idx]    <= upd_pc;
            btb_target[u_btb_idx] <= upd_target;
            btb_is_ret[u_btb_idx] <= upd_is_ret;

            if (upd_taken) begin
                if (pht[u_pht_idx] != 2'b11) pht[u_pht_idx] <= pht[u_pht_idx] + 2'b01;
            end else begin
                if (pht[u_pht_idx] != 2'b00) pht[u_pht_idx] <= pht[u_pht_idx] - 2'b01;
            end
            ghr <= {ghr[GHR_BITS-2:0], upd_taken};

            if (upd_is_call) begin
                ras[ras_sp] <= upd_pc + 64'd4;
                ras_sp <= ras_sp + 1'b1;
            end else if (upd_is_ret && ras_sp != '0) begin
                ras_sp <= ras_sp - 1'b1;
            end
            // Suppress unused warning
            if (upd_mispredict) ;
        end
    end
endmodule
