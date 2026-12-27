// one_bitmask.sv: combinational Arm ARM DecodeBitMasks(N, imms, immr) (rtl-03).
module one_bitmask (
    input  logic        nbit,
    input  logic [5:0]  imms,
    input  logic [5:0]  immr,
    input  logic        sf,
    output logic [63:0] wmask,
    output logic [63:0] tmask,
    output logic        valid
);
    logic [6:0]  bits;
    int          len;
    logic [5:0]  levels, s, r, d;
    logic [6:0]  esize;
    logic [63:0] welem, telem, rpat;

    always_comb begin
        bits  = {nbit, ~imms};
        len   = -1;
        for (int i = 0; i <= 6; i++) begin
            if (bits[i]) len = i;
        end
        valid = (len >= 1);
        wmask = 64'd0;
        tmask = 64'd0;
        if (valid) begin
            esize  = 7'd1 << len;
            levels = esize[5:0] - 6'd1;
            s      = imms & levels;
            r      = immr & levels;
            d      = (s - r) & levels;
            welem  = (s == 6'd63) ? 64'hffff_ffff_ffff_ffff : ((64'd1 << (s + 6'd1)) - 64'd1);
            telem  = (d == 6'd63) ? 64'hffff_ffff_ffff_ffff : ((64'd1 << (d + 6'd1)) - 64'd1);
            rpat   = (r == 6'd0)  ? welem : ((welem >> r) | (welem << (esize - {1'b0, r})));
            unique case (esize)
                7'd2:  begin wmask = {32{rpat[1:0]}};  tmask = {32{telem[1:0]}};  end
                7'd4:  begin wmask = {16{rpat[3:0]}};  tmask = {16{telem[3:0]}};  end
                7'd8:  begin wmask = {8{rpat[7:0]}};   tmask = {8{telem[7:0]}};   end
                7'd16: begin wmask = {4{rpat[15:0]}};  tmask = {4{telem[15:0]}};  end
                7'd32: begin wmask = {2{rpat[31:0]}};  tmask = {2{telem[31:0]}};  end
                default: begin wmask = rpat;           tmask = telem;             end
            endcase
            if (!sf) begin
                wmask = {32'd0, wmask[31:0]};
                tmask = {32'd0, tmask[31:0]};
            end
        end
    end
endmodule
