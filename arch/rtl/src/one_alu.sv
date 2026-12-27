// one_alu.sv: 64/32-bit AArch64 ALU with NZCV flag generation (rtl-01).
module one_alu (
    input  logic [63:0] a,
    input  logic [63:0] b,
    input  logic        sf,      // 1 = 64-bit, 0 = 32-bit
    input  logic        cin,
    input  logic [3:0]  op,
    output logic [63:0] res,
    output logic [3:0]  nzcv     // {N, Z, C, V}
);
    localparam logic [3:0] ALU_ADD = 4'd0;
    localparam logic [3:0] ALU_SUB = 4'd1;
    localparam logic [3:0] ALU_AND = 4'd2;
    localparam logic [3:0] ALU_ORR = 4'd3;
    localparam logic [3:0] ALU_EOR = 4'd4;
    localparam logic [3:0] ALU_LSL = 4'd5;
    localparam logic [3:0] ALU_LSR = 4'd6;
    localparam logic [3:0] ALU_ASR = 4'd7;
    localparam logic [3:0] ALU_ROR = 4'd8;
    localparam logic [3:0] ALU_ADC = 4'd9;
    localparam logic [3:0] ALU_SBC = 4'd10;

    logic [63:0] a_m, b_m, b_eff;
    logic        c_eff;
    logic [64:0] sum65;
    logic [32:0] sum33;
    logic        n_f, z_f, c_f, v_f;
    logic [5:0]  sh64;
    logic [4:0]  sh32;

    always_comb begin
        a_m   = sf ? a : {32'd0, a[31:0]};
        b_m   = sf ? b : {32'd0, b[31:0]};
        b_eff = b_m;
        c_eff = 1'b0;
        sh64  = b[5:0];
        sh32  = b[4:0];
        res   = 64'd0;
        n_f   = 1'b0;
        z_f   = 1'b0;
        c_f   = 1'b0;
        v_f   = 1'b0;

        if (op == ALU_SUB) begin
            b_eff = sf ? ~b_m : {32'd0, ~b_m[31:0]};
            c_eff = 1'b1;
        end else if (op == ALU_ADC) begin
            c_eff = cin;
        end else if (op == ALU_SBC) begin
            b_eff = sf ? ~b_m : {32'd0, ~b_m[31:0]};
            c_eff = cin;
        end

        sum65 = {1'b0, a_m} + {1'b0, b_eff} + {64'd0, c_eff};
        sum33 = {1'b0, a_m[31:0]} + {1'b0, b_eff[31:0]} + {32'd0, c_eff};

        unique case (op)
            ALU_ADD, ALU_SUB, ALU_ADC, ALU_SBC: begin
                if (sf) begin
                    res = sum65[63:0];
                    n_f = res[63];
                    z_f = (res == 64'd0);
                    c_f = sum65[64];
                    v_f = (~(a_m[63] ^ b_eff[63])) & (a_m[63] ^ res[63]);
                end else begin
                    res = {32'd0, sum33[31:0]};
                    n_f = res[31];
                    z_f = (res[31:0] == 32'd0);
                    c_f = sum33[32];
                    v_f = (~(a_m[31] ^ b_eff[31])) & (a_m[31] ^ res[31]);
                end
            end
            ALU_AND: begin
                res = a_m & b_m;
                n_f = sf ? res[63] : res[31];
                z_f = sf ? (res == 64'd0) : (res[31:0] == 32'd0);
            end
            ALU_ORR: begin
                res = a_m | b_m;
                n_f = sf ? res[63] : res[31];
                z_f = sf ? (res == 64'd0) : (res[31:0] == 32'd0);
            end
            ALU_EOR: begin
                res = a_m ^ b_m;
                n_f = sf ? res[63] : res[31];
                z_f = sf ? (res == 64'd0) : (res[31:0] == 32'd0);
            end
            ALU_LSL: begin
                res = sf ? (a_m << sh64) : {32'd0, a_m[31:0] << sh32};
            end
            ALU_LSR: begin
                res = sf ? (a_m >> sh64) : {32'd0, a_m[31:0] >> sh32};
            end
            ALU_ASR: begin
                res = sf ? ($signed(a_m) >>> sh64)
                         : {32'd0, 32'($signed(a_m[31:0]) >>> sh32)};
            end
            ALU_ROR: begin
                if (sf)
                    res = (sh64 == 6'd0) ? a_m : ((a_m >> sh64) | (a_m << (7'd64 - {1'b0, sh64})));
                else
                    res = (sh32 == 5'd0) ? {32'd0, a_m[31:0]}
                                         : {32'd0, (a_m[31:0] >> sh32) | (a_m[31:0] << (6'd32 - {1'b0, sh32}))};
            end
            default: res = 64'd0;
        endcase

        nzcv = {n_f, z_f, c_f, v_f};
    end
endmodule
