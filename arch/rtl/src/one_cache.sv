// rtl-07: Direct-mapped write-back cache with valid/ready handshake and MMIO bypass.
module one_cache #(
    parameter int LINES      = 64,
    parameter int LINE_BYTES = 64
) (
    input  logic        clk,
    input  logic        rst_n,

    // CPU side request/response
    input  logic        req_valid,
    output logic        req_ready,
    input  logic        req_write,
    input  logic [63:0] req_addr,
    input  logic [63:0] req_wdata,
    output logic        resp_valid,
    output logic [63:0] resp_rdata,
    output logic        is_mmio,

    // Backing memory side (cache-line refill / write-back)
    output logic        mem_req_valid,
    input  logic        mem_req_ready,
    output logic        mem_req_write,
    output logic [63:0] mem_req_addr,
    output logic [63:0] mem_req_wdata,
    input  logic        mem_resp_valid,
    input  logic [63:0] mem_resp_rdata
);
    localparam int OFF_BITS = $clog2(LINE_BYTES);
    localparam int IDX_BITS = $clog2(LINES);
    localparam int TAG_BITS = 64 - OFF_BITS - IDX_BITS;

    typedef enum logic [1:0] {
        ST_IDLE   = 2'd0,
        ST_WB     = 2'd1,
        ST_REFILL = 2'd2,
        ST_RESP   = 2'd3
    } state_t;

    state_t state;
    logic                valid_arr [LINES-1:0];
    logic                dirty_arr [LINES-1:0];
    logic [TAG_BITS-1:0] tag_arr   [LINES-1:0];
    logic [63:0]         data_arr  [LINES-1:0];

    logic                lat_write;
    logic [63:0]         lat_addr;
    logic [63:0]         lat_wdata;
    logic [63:0]         lat_rdata;
    logic [IDX_BITS-1:0] idx;
    logic [TAG_BITS-1:0] tag;
    logic [IDX_BITS-1:0] lat_idx;

    assign is_mmio = (req_addr < 64'h0000_0000_4000_0000);
    assign idx = req_addr[OFF_BITS+IDX_BITS-1:OFF_BITS];
    assign tag = req_addr[63:OFF_BITS+IDX_BITS];
    assign lat_idx = lat_addr[OFF_BITS+IDX_BITS-1:OFF_BITS];

    always_comb begin
        req_ready     = (state == ST_IDLE);
        resp_valid    = 1'b0;
        resp_rdata    = (state == ST_RESP) ? lat_rdata : 64'd0;
        mem_req_valid = 1'b0;
        mem_req_write = 1'b0;
        mem_req_addr  = 64'd0;
        mem_req_wdata = 64'd0;

        if (state == ST_IDLE && req_valid && is_mmio) begin
            mem_req_valid = 1'b1;
            mem_req_write = req_write;
            mem_req_addr  = req_addr;
            mem_req_wdata = req_wdata;
            resp_valid    = mem_resp_valid;
            resp_rdata    = mem_resp_rdata;
        end else if (state == ST_WB) begin
            mem_req_valid = 1'b1;
            mem_req_write = 1'b1;
            mem_req_addr  = {tag_arr[lat_idx], lat_idx, {OFF_BITS{1'b0}}};
            mem_req_wdata = data_arr[lat_idx];
        end else if (state == ST_REFILL) begin
            mem_req_valid = 1'b1;
            mem_req_write = 1'b0;
            mem_req_addr  = lat_addr;
        end else if (state == ST_RESP) begin
            resp_valid = 1'b1;
        end
    end

    integer i;
    logic [IDX_BITS-1:0] li;
    logic [TAG_BITS-1:0] lt;
    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            state     <= ST_IDLE;
            lat_write <= 1'b0;
            lat_addr  <= 64'd0;
            lat_wdata <= 64'd0;
            lat_rdata <= 64'd0;
            for (i = 0; i < LINES; i = i + 1) begin
                valid_arr[i] <= 1'b0;
                dirty_arr[i] <= 1'b0;
                tag_arr[i]   <= '0;
                data_arr[i]  <= 64'd0;
            end
        end else begin
            case (state)
            ST_IDLE: begin
                if (req_valid && !is_mmio) begin
                    lat_write <= req_write;
                    lat_addr  <= req_addr;
                    lat_wdata <= req_wdata;
                    if (valid_arr[idx] && tag_arr[idx] == tag) begin
                        if (req_write) begin
                            data_arr[idx]  <= req_wdata;
                            dirty_arr[idx] <= 1'b1;
                            lat_rdata      <= req_wdata;
                        end else begin
                            lat_rdata      <= data_arr[idx];
                        end
                        state <= ST_RESP;
                    end else if (valid_arr[idx] && dirty_arr[idx]) begin
                        state <= ST_WB;
                    end else begin
                        state <= ST_REFILL;
                    end
                end
            end
            ST_WB: begin
                if (mem_req_ready) state <= ST_REFILL;
            end
            ST_REFILL: begin
                if (mem_resp_valid) begin
                    li = lat_addr[OFF_BITS+IDX_BITS-1:OFF_BITS];
                    lt = lat_addr[63:OFF_BITS+IDX_BITS];
                    valid_arr[li] <= 1'b1;
                    tag_arr[li]   <= lt;
                    data_arr[li]  <= lat_write ? lat_wdata : mem_resp_rdata;
                    lat_rdata     <= lat_write ? lat_wdata : mem_resp_rdata;
                    dirty_arr[li] <= lat_write;
                    state         <= ST_RESP;
                end
            end
            ST_RESP: begin
                state <= ST_IDLE;
            end
            default: state <= ST_IDLE;
            endcase
        end
    end
endmodule
