// one_div.sv: multi-cycle restoring 64/32-bit integer divider for UDIV/SDIV (rtl-03).
module one_div (
    input  logic        clk,
    input  logic        rst_n,
    input  logic        start,
    input  logic        sf,
    input  logic        is_signed,
    input  logic [63:0] dividend,
    input  logic [63:0] divisor,
    output logic        busy,
    output logic        done,
    output logic [63:0] quotient
);
    logic [63:0] mag_n, mag_d, rem, quot;
    logic        neg_q, cur_sf;
    logic [6:0]  cnt;

    logic [63:0] n_m, d_m;
    logic        n_neg, d_neg;
    logic [64:0] trial;

    always_comb begin
        n_m   = sf ? dividend : {32'd0, dividend[31:0]};
        d_m   = sf ? divisor  : {32'd0, divisor[31:0]};
        n_neg = is_signed && (sf ? n_m[63] : n_m[31]);
        d_neg = is_signed && (sf ? d_m[63] : d_m[31]);
        trial = {rem[63:0], mag_n[63]} - {1'b0, mag_d};
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            busy     <= 1'b0;
            done     <= 1'b0;
            quotient <= 64'd0;
            mag_n    <= 64'd0;
            mag_d    <= 64'd0;
            rem      <= 64'd0;
            quot     <= 64'd0;
            neg_q    <= 1'b0;
            cur_sf   <= 1'b1;
            cnt      <= 7'd0;
        end else begin
            done <= 1'b0;
            if (start && !busy) begin
                // AArch64 UDIV/SDIV edge cases: div-by-0 -> 0, INT_MIN / -1 -> INT_MIN.
                if (d_m == 64'd0) begin
                    quotient <= 64'd0;
                    done     <= 1'b1;
                end else if (is_signed && sf && n_m == 64'h8000_0000_0000_0000 && d_m == 64'hffff_ffff_ffff_ffff) begin
                    quotient <= 64'h8000_0000_0000_0000;
                    done     <= 1'b1;
                end else if (is_signed && !sf && n_m[31:0] == 32'h8000_0000 && d_m[31:0] == 32'hffff_ffff) begin
                    quotient <= 64'h0000_0000_8000_0000;
                    done     <= 1'b1;
                end else begin
                    mag_n  <= n_neg ? (sf ? (64'd0 - n_m) : {32'd0 - n_m[31:0], 32'd0})
                                    : (sf ? n_m : {n_m[31:0], 32'd0});
                    mag_d  <= d_neg ? (sf ? (64'd0 - d_m) : {32'd0, 32'd0 - d_m[31:0]}) : d_m;
                    rem    <= 64'd0;
                    quot   <= 64'd0;
                    neg_q  <= n_neg ^ d_neg;
                    cur_sf <= sf;
                    cnt    <= sf ? 7'd64 : 7'd32;
                    busy   <= 1'b1;
                end
            end else if (busy) begin
                if (!trial[64]) begin
                    rem  <= trial[63:0];
                    quot <= {quot[62:0], 1'b1};
                end else begin
                    rem  <= {rem[62:0], mag_n[63]};
                    quot <= {quot[62:0], 1'b0};
                end
                mag_n <= {mag_n[62:0], 1'b0};
                cnt   <= cnt - 7'd1;
                if (cnt == 7'd1) begin
                    logic [63:0] final_q = !trial[64] ? {quot[62:0], 1'b1} : {quot[62:0], 1'b0};
                    busy     <= 1'b0;
                    done     <= 1'b1;
                    quotient <= cur_sf ? (neg_q ? (64'd0 - final_q) : final_q)
                                       : {32'd0, neg_q ? (32'd0 - final_q[31:0]) : final_q[31:0]};
                end
            end
        end
    end
endmodule
