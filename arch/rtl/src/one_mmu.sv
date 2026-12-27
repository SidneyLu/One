// rtl-11: VMSAv8-64 Stage 1 MMU with 16-entry direct-mapped TLB and PTW FSM.
module one_mmu #(
    parameter int TLB_ENTRIES = 16
) (
    input  logic        clk,
    input  logic        rst_n,

    input  logic        mmu_en,
    input  logic [63:0] ttbr0_el1,
    input  logic [63:0] ttbr1_el1,
    input  logic        tlbi_all,

    // Translation request
    input  logic        req_valid,
    input  logic [63:0] req_va,
    output logic        resp_valid,
    output logic [63:0] resp_pa,
    output logic        resp_fault,
    output logic [5:0]  resp_fsc,

    // Backing physical memory interface for descriptor reads
    output logic        ptw_req_valid,
    output logic [63:0] ptw_req_addr,
    input  logic        ptw_resp_valid,
    input  logic [63:0] ptw_resp_data
);
    localparam int IDX_BITS = $clog2(TLB_ENTRIES);

    typedef enum logic [2:0] {
        ST_IDLE = 3'd0,
        ST_L0   = 3'd1,
        ST_L1   = 3'd2,
        ST_L2   = 3'd3,
        ST_L3   = 3'd4
    } state_t;

    state_t state;
    logic        tlb_valid [TLB_ENTRIES-1:0];
    logic [51:0] tlb_vpn   [TLB_ENTRIES-1:0];
    logic [51:0] tlb_ppn   [TLB_ENTRIES-1:0];

    logic [63:0] lat_va;
    logic [63:0] tbl_base;
    logic [IDX_BITS-1:0] tidx;
    assign tidx = req_va[12 + IDX_BITS - 1 : 12];

    always_comb begin
        resp_valid    = 1'b0;
        resp_pa       = req_va;
        resp_fault    = 1'b0;
        resp_fsc      = 6'd0;
        ptw_req_valid = 1'b0;
        ptw_req_addr  = 64'd0;

        if (!mmu_en && req_valid) begin
            resp_valid = 1'b1;
            resp_pa    = req_va;
        end else if (state == ST_IDLE && req_valid) begin
            if (tlb_valid[tidx] && tlb_vpn[tidx] == req_va[63:12]) begin
                resp_valid = 1'b1;
                resp_pa    = {tlb_ppn[tidx], req_va[11:0]};
            end
        end else if (state == ST_L0) begin
            ptw_req_valid = 1'b1;
            ptw_req_addr  = tbl_base + {52'd0, lat_va[47:39], 3'b000};
        end else if (state == ST_L1) begin
            ptw_req_valid = 1'b1;
            ptw_req_addr  = tbl_base + {52'd0, lat_va[38:30], 3'b000};
        end else if (state == ST_L2) begin
            ptw_req_valid = 1'b1;
            ptw_req_addr  = tbl_base + {52'd0, lat_va[29:21], 3'b000};
        end else if (state == ST_L3) begin
            ptw_req_valid = 1'b1;
            ptw_req_addr  = tbl_base + {52'd0, lat_va[20:12], 3'b000};
        end
    end

    integer i;
    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n || tlbi_all) begin
            state    <= ST_IDLE;
            lat_va   <= 64'd0;
            tbl_base <= 64'd0;
            for (i = 0; i < TLB_ENTRIES; i = i + 1) begin
                tlb_valid[i] <= 1'b0;
                tlb_vpn[i]   <= 52'd0;
                tlb_ppn[i]   <= 52'd0;
            end
        end else begin
            case (state)
            ST_IDLE: begin
                if (mmu_en && req_valid && !(tlb_valid[tidx] && tlb_vpn[tidx] == req_va[63:12])) begin
                    lat_va   <= req_va;
                    tbl_base <= (req_va[63] ? ttbr1_el1 : ttbr0_el1) & 64'h0000_FFFF_FFFF_F000;
                    state    <= ST_L0;
                end
            end
            ST_L0: if (ptw_resp_valid) begin
                if (!ptw_resp_data[0] || !ptw_resp_data[1]) state <= ST_IDLE;
                else begin tbl_base <= ptw_resp_data & 64'h0000_FFFF_FFFF_F000; state <= ST_L1; end
            end
            ST_L1: if (ptw_resp_valid) begin
                if (!ptw_resp_data[0]) state <= ST_IDLE;
                else if (ptw_resp_data[1]) begin tbl_base <= ptw_resp_data & 64'h0000_FFFF_FFFF_F000; state <= ST_L2; end
                else begin
                    tlb_valid[lat_va[12+IDX_BITS-1:12]] <= 1'b1;
                    tlb_vpn[lat_va[12+IDX_BITS-1:12]]   <= lat_va[63:12];
                    tlb_ppn[lat_va[12+IDX_BITS-1:12]]   <= {16'd0, ptw_resp_data[47:30], lat_va[29:12]};
                    state <= ST_IDLE;
                end
            end
            ST_L2: if (ptw_resp_valid) begin
                if (!ptw_resp_data[0]) state <= ST_IDLE;
                else if (ptw_resp_data[1]) begin tbl_base <= ptw_resp_data & 64'h0000_FFFF_FFFF_F000; state <= ST_L3; end
                else begin
                    tlb_valid[lat_va[12+IDX_BITS-1:12]] <= 1'b1;
                    tlb_vpn[lat_va[12+IDX_BITS-1:12]]   <= lat_va[63:12];
                    tlb_ppn[lat_va[12+IDX_BITS-1:12]]   <= {16'd0, ptw_resp_data[47:21], lat_va[20:12]};
                    state <= ST_IDLE;
                end
            end
            ST_L3: if (ptw_resp_valid) begin
                if (ptw_resp_data[0] && ptw_resp_data[1]) begin
                    tlb_valid[lat_va[12+IDX_BITS-1:12]] <= 1'b1;
                    tlb_vpn[lat_va[12+IDX_BITS-1:12]]   <= lat_va[63:12];
                    tlb_ppn[lat_va[12+IDX_BITS-1:12]]   <= {16'd0, ptw_resp_data[47:12]};
                end
                state <= ST_IDLE;
            end
            default: state <= ST_IDLE;
            endcase
        end
    end
endmodule
