// one_cpu_top.sv: single-cycle mini-A64 CPU (rtl-02).
module one_cpu_top #(parameter int VLEN = 128) (
    input logic clk,
    input logic rst_n
);
`include "one_dpi.svh"

    logic [63:0] gpr [0:31];
    logic [63:0] pc;
    logic [3:0]  nzcv; // {N, Z, C, V}

    function automatic logic [63:0] get_x(input logic [4:0] r);
        return (r == 5'd31) ? 64'd0 : gpr[r];
    endfunction

    function automatic logic [63:0] get_xn_sp(input logic [4:0] r);
        return gpr[r];
    endfunction

    function automatic logic [63:0] sext64(input logic [63:0] v, input int bits);
        int sh = 64 - bits;
        return 64'($signed(v << sh) >>> sh);
    endfunction

    function automatic logic cond_holds(input logic [3:0] flg, input logic [3:0] cond);
        logic n = flg[3], z = flg[2], c = flg[1], v = flg[0];
        logic r;
        unique case (cond[3:1])
            3'd0: r = z;
            3'd1: r = c;
            3'd2: r = n;
            3'd3: r = v;
            3'd4: r = c & ~z;
            3'd5: r = (n == v);
            3'd6: r = (n == v) & ~z;
            default: r = 1'b1;
        endcase
        if (cond[0] && cond != 4'hf) r = ~r;
        return r;
    endfunction

    // Combinational fetch
    logic [63:0] fetch_word;
    logic [31:0] insn;
    always_comb begin
        fetch_word = one_pmem_read(pc);
        insn       = pc[2] ? fetch_word[63:32] : fetch_word[31:0];
    end

    // ALU instance for add/sub/logic
    logic [63:0] alu_a, alu_b, alu_res;
    logic [3:0]  alu_op, alu_nzcv;
    logic        alu_sf;

    one_alu u_alu (
        .a    (alu_a),
        .b    (alu_b),
        .sf   (alu_sf),
        .cin  (1'b0),
        .op   (alu_op),
        .res  (alu_res),
        .nzcv (alu_nzcv)
    );

    // Decode & control signals
    logic [4:0]  rd, rn, rm;
    logic [63:0] next_pc, wb_val;
    logic [3:0]  next_nzcv;
    logic        wb_en, wb_sp;
    logic        do_store, is_byte;
    logic [63:0] mem_addr, store_val;
    logic        do_semi;

    always_comb begin
        rd        = insn[4:0];
        rn        = insn[9:5];
        rm        = insn[20:16];
        alu_a     = 64'd0;
        alu_b     = 64'd0;
        alu_op    = 4'd0;
        alu_sf    = 1'b1;
        next_pc   = pc + 64'd4;
        next_nzcv = nzcv;
        wb_en     = 1'b0;
        wb_sp     = 1'b0;
        wb_val    = 64'd0;
        do_store  = 1'b0;
        is_byte   = 1'b0;
        mem_addr  = 64'd0;
        store_val = 64'd0;
        do_semi   = 1'b0;

        // ADR
        if ((insn & 32'h9f00_0000) == 32'h1000_0000) begin
            logic [20:0] imm21 = {insn[23:5], insn[30:29]};
            wb_en  = (rd != 5'd31);
            wb_val = pc + sext64({43'd0, imm21}, 21);
        end
        // MOVZ / MOVK
        else if ((insn & 32'h7f80_0000) == 32'h5280_0000) begin
            logic [5:0] pos = {insn[22:21], 4'd0};
            wb_en  = (rd != 5'd31);
            wb_val = {48'd0, insn[20:5]} << pos;
            if (!insn[31]) wb_val = {32'd0, wb_val[31:0]};
        end else if ((insn & 32'h7f80_0000) == 32'h7280_0000) begin
            logic [5:0]  pos = {insn[22:21], 4'd0};
            logic [63:0] mask = 64'hffff << pos;
            wb_en  = (rd != 5'd31);
            wb_val = (get_x(rd) & ~mask) | ({48'd0, insn[20:5]} << pos);
            if (!insn[31]) wb_val = {32'd0, wb_val[31:0]};
        end
        // ADD/ADDS/SUB/SUBS (immediate)
        else if ((insn & 32'h1f80_0000) == 32'h1100_0000) begin
            alu_sf = insn[31];
            alu_a  = get_xn_sp(rn);
            alu_b  = insn[22] ? {40'd0, insn[21:10], 12'd0} : {52'd0, insn[21:10]};
            alu_op = insn[30] ? 4'd1 : 4'd0;
            wb_val = alu_res;
            if (insn[29]) begin
                next_nzcv = alu_nzcv;
                wb_en     = (rd != 5'd31);
            end else begin
                wb_en = 1'b1;
                wb_sp = (rd == 5'd31);
            end
        end
        // ADD/ADDS/SUB/SUBS (shifted reg, sf=1/0)
        else if ((insn & 32'h1f20_0000) == 32'h0b00_0000) begin
            alu_sf = insn[31];
            alu_a  = get_x(rn);
            alu_b  = get_x(rm);
            alu_op = insn[30] ? 4'd1 : 4'd0;
            wb_val = alu_res;
            wb_en  = (rd != 5'd31);
            if (insn[29]) next_nzcv = alu_nzcv;
        end
        // Logical shifted reg (AND/ORR/EOR)
        else if ((insn & 32'h1f00_0000) == 32'h0a00_0000) begin
            alu_sf = insn[31];
            alu_a  = get_x(rn);
            alu_b  = get_x(rm);
            unique case (insn[30:29])
                2'b00: alu_op = 4'd2;
                2'b01: alu_op = 4'd3;
                2'b10: alu_op = 4'd4;
                default: alu_op = 4'd2;
            endcase
            wb_val = alu_res;
            wb_en  = (rd != 5'd31);
            if (insn[30:29] == 2'b11) next_nzcv = {alu_nzcv[3:2], 2'b00};
        end
        // LDR/STR 64-bit unsigned offset
        else if ((insn & 32'hffc0_0000) == 32'hf940_0000) begin
            mem_addr = get_xn_sp(rn) + {49'd0, insn[21:10], 3'd0};
            wb_en    = (rd != 5'd31);
            wb_val   = one_pmem_read(mem_addr);
        end else if ((insn & 32'hffc0_0000) == 32'hf900_0000) begin
            mem_addr  = get_xn_sp(rn) + {49'd0, insn[21:10], 3'd0};
            do_store  = 1'b1;
            is_byte   = 1'b0;
            store_val = get_x(rd);
        end
        // LDRB/STRB unsigned offset
        else if ((insn & 32'hffc0_0000) == 32'h3940_0000) begin
            logic [63:0] w;
            mem_addr = get_xn_sp(rn) + {52'd0, insn[21:10]};
            w        = one_pmem_read(mem_addr);
            wb_en    = (rd != 5'd31);
            wb_val   = {56'd0, w[mem_addr[2:0]*8 +: 8]};
        end else if ((insn & 32'hffc0_0000) == 32'h3900_0000) begin
            mem_addr  = get_xn_sp(rn) + {52'd0, insn[21:10]};
            do_store  = 1'b1;
            is_byte   = 1'b1;
            store_val = get_x(rd);
        end
        // B / BL
        else if ((insn & 32'h7c00_0000) == 32'h1400_0000) begin
            next_pc = pc + sext64({36'd0, insn[25:0], 2'b00}, 28);
            if (insn[31]) begin
                wb_en  = 1'b1;
                wb_val = pc + 64'd4;
                rd     = 5'd30;
            end
        end
        // B.cond
        else if ((insn & 32'hff00_0010) == 32'h5400_0000) begin
            if (cond_holds(nzcv, insn[3:0]))
                next_pc = pc + sext64({43'd0, insn[23:5], 2'b00}, 21);
        end
        // CBZ / CBNZ
        else if ((insn & 32'h7e00_0000) == 32'h3400_0000) begin
            logic [63:0] v = insn[31] ? get_x(rd) : {32'd0, get_x(rd)[31:0]};
            if (insn[24] ? (v != 64'd0) : (v == 64'd0))
                next_pc = pc + sext64({43'd0, insn[23:5], 2'b00}, 21);
        end
        // RET
        else if ((insn & 32'hffff_fc1f) == 32'hd65f_0000) begin
            next_pc = get_x(rn);
        end
        // HLT #0xF000 (semihosting)
        else if (insn == 32'hd45e_0000) begin
            do_semi = 1'b1;
        end
        // NOP / hints
        else if ((insn & 32'hffff_f01f) == 32'hd503_201f) begin
        end
    end

    initial begin
        for (int i = 0; i < 32; i++) gpr[i] = 64'd0;
        one_set_gpr_ptr(gpr);
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            pc   <= one_reset_pc();
            nzcv <= 4'b0100; // PSTATE = 0x400003c5 (Z=1)
            for (int i = 0; i < 32; i++) gpr[i] <= 64'd0;
        end else begin
            if (do_semi) begin
                gpr[0] <= one_semihost(gpr[0], gpr[1]);
            end else begin
                if (do_store) begin
                    if (is_byte) begin
                        one_pmem_write(mem_addr, {56'd0, store_val[7:0]} << (mem_addr[2:0] * 8),
                                       8'h01 << mem_addr[2:0]);
                    end else begin
                        one_pmem_write(mem_addr, store_val, 8'hff);
                    end
                end
                if (wb_en && (wb_sp || rd != 5'd31)) begin
                    gpr[rd] <= wb_val;
                end
            end
            pc   <= next_pc;
            nzcv <= next_nzcv;
            one_commit(pc, insn, {4'd0, next_nzcv}, 8'h0);
        end
    end
endmodule
