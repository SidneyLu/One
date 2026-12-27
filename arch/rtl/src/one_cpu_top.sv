// one_cpu_top.sv: single-cycle A64 CPU covering the `int` subset with multi-cycle div (rtl-03).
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

    function automatic logic [63:0] shift_val(input logic [63:0] v, input logic [1:0] st,
                                              input logic [5:0] amt, input logic sf);
        logic [4:0] a32 = amt[4:0];
        if (!sf) begin
            unique case (st)
                2'd0: return {32'd0, v[31:0] << a32};
                2'd1: return {32'd0, v[31:0] >> a32};
                2'd2: return {32'd0, 32'($signed(v[31:0]) >>> a32)};
                default: return (a32 == 5'd0) ? {32'd0, v[31:0]}
                                              : {32'd0, (v[31:0] >> a32) | (v[31:0] << (6'd32 - {1'b0, a32}))};
            endcase
        end else begin
            unique case (st)
                2'd0: return v << amt;
                2'd1: return v >> amt;
                2'd2: return 64'($signed(v) >>> amt);
                default: return (amt == 6'd0) ? v : ((v >> amt) | (v << (7'd64 - {1'b0, amt})));
            endcase
        end
    endfunction

    function automatic logic [63:0] extend_val(input logic [63:0] v, input logic [2:0] opt,
                                               input logic [2:0] sh, input logic sf);
        logic [63:0] ext;
        unique case (opt)
            3'd0: ext = {56'd0, v[7:0]};
            3'd1: ext = {48'd0, v[15:0]};
            3'd2: ext = {32'd0, v[31:0]};
            3'd3: ext = v;
            3'd4: ext = {{56{v[7]}}, v[7:0]};
            3'd5: ext = {{48{v[15]}}, v[15:0]};
            3'd6: ext = {{32{v[31]}}, v[31:0]};
            default: ext = v;
        endcase
        ext = ext << sh;
        return sf ? ext : {32'd0, ext[31:0]};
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
        fetch_word = 64'd0;
        if (rst_n) fetch_word = one_pmem_read(pc);
        insn = pc[2] ? fetch_word[63:32] : fetch_word[31:0];
    end

    // Shared ALU
    logic [63:0] alu_a, alu_b, alu_res;
    logic [3:0]  alu_op, alu_nzcv;
    logic        alu_sf, alu_cin;
    one_alu u_alu (
        .a(alu_a), .b(alu_b), .sf(alu_sf), .cin(alu_cin),
        .op(alu_op), .res(alu_res), .nzcv(alu_nzcv)
    );

    // Shared DecodeBitMasks
    logic [63:0] bm_wmask, bm_tmask;
    logic        bm_valid;
    one_bitmask u_bm (
        .nbit(insn[22]), .imms(insn[15:10]), .immr(insn[21:16]),
        .sf(insn[31]), .wmask(bm_wmask), .tmask(bm_tmask), .valid(bm_valid)
    );

    // Multi-cycle divider
    logic        div_start, div_busy, div_done, div_sf, div_signed;
    logic [63:0] div_q;
    one_div u_div (
        .clk(clk), .rst_n(rst_n), .start(div_start),
        .sf(div_sf), .is_signed(div_signed),
        .dividend(get_x(insn[9:5])), .divisor(get_x(insn[20:16])),
        .busy(div_busy), .done(div_done), .quotient(div_q)
    );

    // Decode & execute signals
    logic [4:0]  rd, rn, rm, ra;
    logic [63:0] next_pc, wb_val, wb_val2, wb_addr_val;
    logic [3:0]  next_nzcv;
    logic        wb_en, wb_sp, wb_en2, wb_base_en;
    logic        do_store, do_store2, do_semi;
    logic [1:0]  mem_size;
    logic [63:0] mem_addr, store_val, store_val2;
    logic [7:0]  commit_flags;

    // Memory read helper: routes addresses below RAM_BASE (0x4000_0000) to MMIO.
    function automatic logic [63:0] mem_rd_sized(input logic [63:0] addr, input logic [1:0] sz);
        logic [63:0] w;
        if (addr < 64'h4000_0000) begin
            return one_mmio_read(addr, 32'(1 << sz));
        end
        w = one_pmem_read(addr);
        unique case (sz)
            2'd0: return {56'd0, w[addr[2:0]*8 +: 8]};
            2'd1: return {48'd0, w[addr[2:1]*16 +: 16]};
            2'd2: return {32'd0, w[addr[2]*32 +: 32]};
            default: return w;
        endcase
    endfunction

    always_comb begin
        rd          = insn[4:0];
        rn          = insn[9:5];
        rm          = insn[20:16];
        ra          = insn[14:10];
        alu_a       = 64'd0;
        alu_b       = 64'd0;
        alu_op      = 4'd0;
        alu_sf      = insn[31];
        alu_cin     = 1'b0;
        div_start   = 1'b0;
        div_sf      = insn[31];
        div_signed  = 1'b0;
        next_pc     = pc + 64'd4;
        next_nzcv   = nzcv;
        wb_en       = 1'b0;
        wb_sp       = 1'b0;
        wb_val      = 64'd0;
        wb_en2      = 1'b0;
        wb_val2     = 64'd0;
        wb_base_en  = 1'b0;
        wb_addr_val = 64'd0;
        do_store    = 1'b0;
        do_store2   = 1'b0;
        mem_size    = 2'd3;
        mem_addr    = 64'd0;
        store_val   = 64'd0;
        store_val2   = 64'd0;
        do_semi      = 1'b0;
        commit_flags = 8'h0;

        // ADR / ADRP
        if ((insn & 32'h1f00_0000) == 32'h1000_0000) begin
            logic [20:0] imm21 = {insn[23:5], insn[30:29]};
            logic [63:0] base = insn[31] ? (pc & ~64'hfff) : pc;
            logic [63:0] off  = insn[31] ? (sext64({43'd0, imm21}, 21) << 12) : sext64({43'd0, imm21}, 21);
            wb_en  = (rd != 5'd31);
            wb_val = base + off;
        end
        // ADD/ADDS/SUB/SUBS (imm)
        else if ((insn & 32'h1f80_0000) == 32'h1100_0000) begin
            alu_a  = get_xn_sp(rn);
            alu_b  = insn[22] ? {40'd0, insn[21:10], 12'd0} : {52'd0, insn[21:10]};
            alu_op = insn[30] ? 4'd1 : 4'd0;
            wb_val = alu_res;
            if (insn[29]) begin next_nzcv = alu_nzcv; wb_en = (rd != 5'd31); end
            else begin wb_en = 1'b1; wb_sp = (rd == 5'd31); end
        end
        // Logical (imm)
        else if ((insn & 32'h1f80_0000) == 32'h1200_0000) begin
            alu_a = get_x(rn);
            alu_b = bm_wmask;
            unique case (insn[30:29])
                2'd0: alu_op = 4'd2;
                2'd1: alu_op = 4'd3;
                2'd2: alu_op = 4'd4;
                default: alu_op = 4'd2;
            endcase
            wb_val = alu_res;
            if (insn[30:29] == 2'd3) begin
                next_nzcv = {alu_nzcv[3:2], 2'b00};
                wb_en     = (rd != 5'd31);
            end else begin
                wb_en = 1'b1;
                wb_sp = (rd == 5'd31);
            end
        end
        // MOVN / MOVZ / MOVK
        else if ((insn & 32'h1f80_0000) == 32'h1280_0000) begin
            logic [5:0]  pos = {insn[22:21], 4'd0};
            logic [63:0] mask = 64'hffff << pos;
            wb_en = (rd != 5'd31);
            unique case (insn[30:29])
                2'd0: wb_val = ~({48'd0, insn[20:5]} << pos);
                2'd2: wb_val = {48'd0, insn[20:5]} << pos;
                default: wb_val = (get_x(rd) & ~mask) | ({48'd0, insn[20:5]} << pos);
            endcase
            if (!insn[31]) wb_val = {32'd0, wb_val[31:0]};
        end
        // SBFM / BFM / UBFM
        else if ((insn & 32'h1f80_0000) == 32'h1300_0000) begin
            logic [63:0] rnv = get_x(rn);
            logic [63:0] rdv = get_x(rd);
            logic [63:0] src = insn[31] ? rnv : {32'd0, rnv[31:0]};
            logic [63:0] dst = (insn[30:29] == 2'd1) ? (insn[31] ? rdv : {32'd0, rdv[31:0]}) : 64'd0;
            logic [63:0] rsrc = shift_val(src, 2'd3, insn[21:16], insn[31]);
            logic [63:0] bot = (dst & ~bm_wmask) | (rsrc & bm_wmask);
            logic [63:0] top = src[insn[15:10]] ? 64'hffff_ffff_ffff_ffff : 64'd0;
            wb_en = (rd != 5'd31);
            unique case (insn[30:29])
                2'd0: wb_val = (top & ~bm_tmask) | (bot & bm_tmask);
                2'd1: wb_val = (dst & ~bm_tmask) | (bot & bm_tmask);
                default: wb_val = bot & bm_tmask;
            endcase
            if (!insn[31]) wb_val = {32'd0, wb_val[31:0]};
        end
        // EXTR
        else if ((insn & 32'h1f80_0000) == 32'h1380_0000) begin
            logic [63:0] hi = get_x(rn), lo = get_x(rm);
            logic [5:0]  lsb = insn[15:10];
            wb_en = (rd != 5'd31);
            if (insn[31]) wb_val = (lsb == 6'd0) ? lo : ((lo >> lsb) | (hi << (7'd64 - {1'b0, lsb})));
            else wb_val = {32'd0, 32'({hi[31:0], lo[31:0]} >> lsb[4:0])};
        end
        // Logical (shifted reg)
        else if ((insn & 32'h1f00_0000) == 32'h0a00_0000) begin
            logic [63:0] op2 = shift_val(get_x(rm), insn[23:22], insn[15:10], insn[31]);
            alu_a = get_x(rn);
            alu_b = insn[21] ? ~op2 : op2;
            unique case (insn[30:29])
                2'd0: alu_op = 4'd2;
                2'd1: alu_op = 4'd3;
                2'd2: alu_op = 4'd4;
                default: alu_op = 4'd2;
            endcase
            wb_val = alu_res;
            wb_en  = (rd != 5'd31);
            if (insn[30:29] == 2'd3) next_nzcv = {alu_nzcv[3:2], 2'b00};
        end
        // ADD/ADDS/SUB/SUBS (shifted reg)
        else if ((insn & 32'h1f20_0000) == 32'h0b00_0000 && insn[23:22] != 2'd3) begin
            alu_a  = get_x(rn);
            alu_b  = shift_val(get_x(rm), insn[23:22], insn[15:10], insn[31]);
            alu_op = insn[30] ? 4'd1 : 4'd0;
            wb_val = alu_res;
            wb_en  = (rd != 5'd31);
            if (insn[29]) next_nzcv = alu_nzcv;
        end
        // ADD/ADDS/SUB/SUBS (extended reg)
        else if ((insn & 32'h1f20_0000) == 32'h0b20_0000 && insn[23:22] == 2'd0) begin
            alu_a  = get_xn_sp(rn);
            alu_b  = extend_val(get_x(rm), insn[15:13], insn[12:10], insn[31]);
            alu_op = insn[30] ? 4'd1 : 4'd0;
            wb_val = alu_res;
            if (insn[29]) begin next_nzcv = alu_nzcv; wb_en = (rd != 5'd31); end
            else begin wb_en = 1'b1; wb_sp = (rd == 5'd31); end
        end
        // ADC/ADCS/SBC/SBCS
        else if ((insn & 32'h1fe0_fc00) == 32'h1a00_0000) begin
            alu_a   = get_x(rn);
            alu_b   = get_x(rm);
            alu_cin = nzcv[1];
            alu_op  = insn[30] ? 4'd10 : 4'd9;
            wb_val  = alu_res;
            wb_en   = (rd != 5'd31);
            if (insn[29]) next_nzcv = alu_nzcv;
        end
        // CCMN/CCMP
        else if ((insn & 32'h1fe0_0410) == 32'h1a40_0000) begin
            if (cond_holds(nzcv, insn[15:12])) begin
                alu_a     = get_x(rn);
                alu_b     = insn[11] ? {59'd0, insn[20:16]} : get_x(rm);
                alu_op    = insn[30] ? 4'd1 : 4'd0;
                next_nzcv = alu_nzcv;
            end else begin
                next_nzcv = insn[3:0];
            end
        end
        // CSEL/CSINC/CSINV/CSNEG
        else if ((insn & 32'h1fe0_0800) == 32'h1a80_0000) begin
            logic [63:0] alt = get_x(rm);
            if (insn[30]) alt = ~alt;
            if (insn[10]) alt = alt + 64'd1;
            wb_en  = (rd != 5'd31);
            wb_val = cond_holds(nzcv, insn[15:12]) ? get_x(rn) : alt;
            if (!insn[31]) wb_val = {32'd0, wb_val[31:0]};
        end
        // Data-processing 1-source (RBIT/REV16/REV32/REV/CLZ/CLS)
        else if ((insn & 32'h5fe0_0000) == 32'h5ac0_0000) begin
            logic [63:0] rnv = get_x(rn);
            logic [63:0] s = insn[31] ? rnv : {32'd0, rnv[31:0]};
            int w = insn[31] ? 64 : 32;
            wb_en = (rd != 5'd31);
            unique case (insn[15:10])
                6'd0: for (int i = 0; i < w; i++) wb_val[w-1-i] = s[i];
                6'd1: for (int i = 0; i < (w/16); i++) wb_val[i*16 +: 16] = {s[i*16 +: 8], s[i*16+8 +: 8]};
                6'd2: for (int i = 0; i < (w/32); i++) wb_val[i*32 +: 32] = {s[i*32 +: 8], s[i*32+8 +: 8], s[i*32+16 +: 8], s[i*32+24 +: 8]};
                6'd3: for (int i = 0; i < 8; i++) wb_val[(7-i)*8 +: 8] = s[i*8 +: 8];
                6'd4: begin
                    int c = w;
                    for (int i = 0; i < w; i++) if (s[i]) c = w - 1 - i;
                    wb_val = 64'(c);
                end
                6'd5: begin
                    logic sg = s[w-1];
                    int c = w - 1;
                    for (int i = 0; i < w - 1; i++) if (s[i] != sg) c = w - 2 - i;
                    wb_val = 64'(c);
                end
                default: wb_val = 64'd0;
            endcase
        end
        // Data-processing 2-source (UDIV/SDIV/LSLV/LSRV/ASRV/RORV)
        else if ((insn & 32'h5fe0_0000) == 32'h1ac0_0000) begin
            unique case (insn[15:10])
                6'd2, 6'd3: begin
                    div_signed = insn[10];
                    if (!div_busy && !div_done) div_start = 1'b1;
                    if (div_done) begin
                        wb_en  = (rd != 5'd31);
                        wb_val = div_q;
                    end
                end
                6'd8, 6'd9, 6'd10, 6'd11: begin
                    logic [63:0] shv;
                    shv    = get_x(rm);
                    wb_en  = (rd != 5'd31);
                    wb_val = shift_val(get_x(rn), insn[11:10], shv[5:0], insn[31]);
                end
                default: ;
            endcase
        end
        // Data-processing 3-source (MADD/MSUB/SMADDL/SMSUBL/UMADDL/UMSUBL/SMULH/UMULH)
        else if ((insn & 32'h1f00_0000) == 32'h1b00_0000) begin
            logic [63:0] a = get_x(rn), b = get_x(rm), acc = get_x(ra);
            wb_en = (rd != 5'd31);
            unique case (insn[23:21])
                3'd0: wb_val = insn[15] ? (acc - a * b) : (acc + a * b);
                3'd1: begin
                    logic signed [63:0] p = $signed({{32{a[31]}}, a[31:0]}) * $signed({{32{b[31]}}, b[31:0]});
                    wb_val = insn[15] ? (acc - 64'(p)) : (acc + 64'(p));
                end
                3'd2: begin
                    logic signed [127:0] p = $signed({{64{a[63]}}, a}) * $signed({{64{b[63]}}, b});
                    wb_val = p[127:64];
                end
                3'd5: begin
                    logic [63:0] p = {32'd0, a[31:0]} * {32'd0, b[31:0]};
                    wb_val = insn[15] ? (acc - p) : (acc + p);
                end
                3'd6: begin
                    logic [127:0] p = {64'd0, a} * {64'd0, b};
                    wb_val = p[127:64];
                end
                default: wb_val = 64'd0;
            endcase
            if (!insn[31]) wb_val = {32'd0, wb_val[31:0]};
        end
        // B / BL
        else if ((insn & 32'h7c00_0000) == 32'h1400_0000) begin
            next_pc = pc + sext64({36'd0, insn[25:0], 2'b00}, 28);
            if (insn[31]) begin wb_en = 1'b1; wb_val = pc + 64'd4; rd = 5'd30; end
        end
        // B.cond
        else if ((insn & 32'hff00_0010) == 32'h5400_0000) begin
            if (cond_holds(nzcv, insn[3:0]))
                next_pc = pc + sext64({43'd0, insn[23:5], 2'b00}, 21);
        end
        // CBZ / CBNZ
        else if ((insn & 32'h7e00_0000) == 32'h3400_0000) begin
            logic [63:0] rdv = get_x(rd);
            logic [63:0] v = insn[31] ? rdv : {32'd0, rdv[31:0]};
            if (insn[24] ? (v != 64'd0) : (v == 64'd0))
                next_pc = pc + sext64({43'd0, insn[23:5], 2'b00}, 21);
        end
        // TBZ / TBNZ
        else if ((insn & 32'h7e00_0000) == 32'h3600_0000) begin
            logic [5:0] bp = {insn[31], insn[23:19]};
            logic [63:0] btmp = get_x(rd) >> bp;
            logic bitv = btmp[0];
            if (insn[24] ? bitv : ~bitv)
                next_pc = pc + sext64({48'd0, insn[18:5], 2'b00}, 16);
        end
        // BR / BLR / RET
        else if ((insn & 32'hfe9f_fc1f) == 32'hd61f_0000) begin
            next_pc = get_x(rn);
            if (insn[22:21] == 2'd1) begin wb_en = 1'b1; wb_val = pc + 64'd4; rd = 5'd30; end
        end
        // Literal load (LDR/LDRSW)
        else if ((insn & 32'h3f00_0000) == 32'h1800_0000) begin
            mem_addr = pc + sext64({43'd0, insn[23:5], 2'b00}, 21);
            if (insn[31:30] == 2'd0) begin
                logic [63:0] lv = mem_rd_sized(mem_addr, 2'd2);
                wb_en = (rd != 5'd31);
                wb_val = {32'd0, lv[31:0]};
            end
            else if (insn[31:30] == 2'd1) begin wb_en = (rd != 5'd31); wb_val = mem_rd_sized(mem_addr, 2'd3); end
            else if (insn[31:30] == 2'd2) begin wb_en = (rd != 5'd31); wb_val = sext64(mem_rd_sized(mem_addr, 2'd2), 32); end
        end
        // LDP / STP / LDPSW
        else if ((insn & 32'h3a00_0000) == 32'h2800_0000) begin
            logic [1:0]  opc = insn[31:30];
            logic [1:0]  mode = insn[24:23];
            logic [1:0]  sc = (opc == 2'd2) ? 2'd3 : 2'd2;
            logic [63:0] off = sext64({57'd0, insn[21:15]}, 7) << sc;
            logic [63:0] base = get_xn_sp(rn);
            logic [63:0] step = 64'd1 << sc;
            mem_addr = (mode == 2'd1) ? base : (base + off);
            mem_size = sc;
            if (insn[22]) begin
                logic [63:0] v1 = mem_rd_sized(mem_addr, sc);
                logic [63:0] v2 = mem_rd_sized(mem_addr + step, sc);
                wb_en   = (rd != 5'd31);
                wb_en2  = (insn[14:10] != 5'd31);
                wb_val  = (opc == 2'd1) ? sext64(v1, 32) : v1;
                wb_val2 = (opc == 2'd1) ? sext64(v2, 32) : v2;
            end else begin
                do_store   = 1'b1;
                do_store2  = 1'b1;
                store_val  = get_x(rd);
                store_val2 = get_x(insn[14:10]);
            end
            if (mode == 2'd1 || mode == 2'd3) begin
                wb_base_en  = 1'b1;
                wb_addr_val = base + off;
            end
        end
        // Single load/store (unsigned imm)
        else if ((insn & 32'h3b00_0000) == 32'h3900_0000) begin
            mem_size = insn[31:30];
            mem_addr = get_xn_sp(rn) + ({52'd0, insn[21:10]} << mem_size);
            if (insn[23:22] == 2'd0) begin do_store = 1'b1; store_val = get_x(rd); end
            else if (insn[23:22] == 2'd1) begin wb_en = (rd != 5'd31); wb_val = mem_rd_sized(mem_addr, mem_size); commit_flags[0] = (mem_addr < 64'h4000_0000); end
            else if (insn[23:22] == 2'd2) begin wb_en = (rd != 5'd31); wb_val = sext64(mem_rd_sized(mem_addr, mem_size), 8 << mem_size); commit_flags[0] = (mem_addr < 64'h4000_0000); end
            else if (mem_size != 2'd2) begin
                wb_en  = (rd != 5'd31);
                wb_val = {32'd0, 32'(sext64(mem_rd_sized(mem_addr, mem_size), 8 << mem_size))};
                commit_flags[0] = (mem_addr < 64'h4000_0000);
            end
        end
        // Single load/store (unscaled, pre/post-index, reg offset)
        else if ((insn & 32'h3b00_0000) == 32'h3800_0000) begin
            logic [63:0] base = get_xn_sp(rn);
            mem_size = insn[31:30];
            if (!insn[21]) begin
                logic [63:0] off = sext64({55'd0, insn[20:12]}, 9);
                mem_addr = (insn[11:10] == 2'd1) ? base : (base + off);
                if (insn[11:10] == 2'd1 || insn[11:10] == 2'd3) begin wb_base_en = 1'b1; wb_addr_val = base + off; end
            end else if (insn[11:10] == 2'd2) begin
                logic [2:0] sh = insn[12] ? {1'b0, mem_size} : 3'd0;
                mem_addr = base + extend_val(get_x(rm), insn[15:13], sh, 1'b1);
            end
            if (insn[23:22] == 2'd0) begin do_store = 1'b1; store_val = get_x(rd); end
            else if (insn[23:22] == 2'd1) begin wb_en = (rd != 5'd31); wb_val = mem_rd_sized(mem_addr, mem_size); commit_flags[0] = (mem_addr < 64'h4000_0000); end
            else if (insn[23:22] == 2'd2) begin wb_en = (rd != 5'd31); wb_val = sext64(mem_rd_sized(mem_addr, mem_size), 8 << mem_size); commit_flags[0] = (mem_addr < 64'h4000_0000); end
            else if (mem_size != 2'd2) begin
                wb_en  = (rd != 5'd31);
                wb_val = {32'd0, 32'(sext64(mem_rd_sized(mem_addr, mem_size), 8 << mem_size))};
                commit_flags[0] = (mem_addr < 64'h4000_0000);
            end
        end
        // HLT #0xF000 (semihosting)
        else if (insn == 32'hd45e_0000) begin
            do_semi = 1'b1;
        end
    end

    task automatic write_sized(input logic [63:0] addr, input logic [1:0] sz, input logic [63:0] val);
        if (addr < 64'h4000_0000) begin
            one_mmio_write(addr, 32'(1 << sz), val);
        end else begin
            unique case (sz)
                2'd0: one_pmem_write(addr, {56'd0, val[7:0]} << (addr[2:0]*8), 8'h01 << addr[2:0]);
                2'd1: one_pmem_write(addr, {48'd0, val[15:0]} << (addr[2:1]*16), 8'h03 << (addr[2:1]*2));
                2'd2: one_pmem_write(addr, {32'd0, val[31:0]} << (addr[2]*32), 8'h0f << (addr[2]*4));
                default: one_pmem_write(addr, val, 8'hff);
            endcase
        end
    endtask

    initial begin
        for (int i = 0; i < 32; i++) gpr[i] = 64'd0;
        one_set_gpr_ptr(gpr);
    end

    always_ff @(posedge clk) begin
        if (!rst_n) begin
            pc   <= one_reset_pc();
            nzcv <= 4'b0100; // PSTATE = 0x400003c5 (Z=1)
            for (int i = 0; i < 32; i++) gpr[i] <= 64'd0;
        end else if (div_start || div_busy) begin
            // Stall PC and suppress commit while multi-cycle divider runs.
        end else begin
            if (do_semi) begin
                gpr[0] <= one_semihost(gpr[0], gpr[1]);
            end else begin
                if (do_store)  write_sized(mem_addr, mem_size, store_val);
                if (do_store2) write_sized(mem_addr + (64'd1 << mem_size), mem_size, store_val2);
                if (wb_base_en) gpr[rn] <= wb_addr_val;
                if (wb_en && (wb_sp || rd != 5'd31)) gpr[rd] <= wb_val;
                if (wb_en2 && insn[14:10] != 5'd31) gpr[insn[14:10]] <= wb_val2;
            end
            pc   <= next_pc;
            nzcv <= next_nzcv;
            one_commit(pc, insn, {4'd0, next_nzcv}, commit_flags);
        end
    end
endmodule
