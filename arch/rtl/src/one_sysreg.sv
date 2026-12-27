// rtl-08: EL0/EL1 system register file, precise exception entry/ERET and generic timer PPI 30.
module one_sysreg (
    input  logic        clk,
    input  logic        rst_n,

    // Current privilege & PSTATE
    output logic [1:0]  current_el,
    output logic [31:0] pstate_out,

    // MRS / MSR interface
    input  logic [15:0] sys_key,
    input  logic        sys_wen,
    input  logic [63:0] sys_wdata,
    output logic [63:0] sys_rdata,

    // Precise exception / ERET (WB stage)
    input  logic        exc_valid,
    input  logic        exc_is_irq,
    input  logic [5:0]  exc_ec,
    input  logic [24:0] exc_iss,
    input  logic [63:0] exc_pc,
    input  logic [63:0] exc_far,
    input  logic        eret_valid,
    output logic [63:0] exc_target_pc,

    // Generic timer PPI 30 level output
    input  logic [63:0] cntpct,
    output logic        timer_ppi_level
);
    logic [63:0] vbar_el1;
    logic [63:0] elr_el1;
    logic [63:0] spsr_el1;
    logic [63:0] esr_el1;
    logic [63:0] far_el1;
    logic [63:0] sctlr_el1;
    logic [63:0] tpidr_el0;
    logic [63:0] tpidr_el1;
    logic [63:0] cntp_ctl_el0;
    logic [63:0] cntp_cval_el0;
    logic [31:0] pstate;

    assign current_el      = pstate[3:2];
    assign pstate_out      = pstate;
    assign timer_ppi_level = cntp_ctl_el0[0] && !cntp_ctl_el0[1] && (cntpct >= cntp_cval_el0);

    logic [63:0] vec_off;

    always_comb begin
        sys_rdata = 64'd0;
        vec_off = 64'd0;
        case (sys_key)
            16'hC080: sys_rdata = sctlr_el1;
            16'hC200: sys_rdata = spsr_el1;
            16'hC201: sys_rdata = elr_el1;
            16'hC290: sys_rdata = esr_el1;
            16'hC300: sys_rdata = far_el1;
            16'hC600: sys_rdata = vbar_el1;
            16'hC684: sys_rdata = tpidr_el1;
            16'hDE82: sys_rdata = tpidr_el0;
            16'hDF11: sys_rdata = cntp_ctl_el0;
            16'hDF12: sys_rdata = cntp_cval_el0;
            default:  sys_rdata = 64'd0;
        endcase

        if (exc_valid) begin
            if (current_el == 2'd0)
                vec_off = exc_is_irq ? 64'h480 : 64'h400;
            else if (pstate[0])
                vec_off = exc_is_irq ? 64'h280 : 64'h200;
            else
                vec_off = exc_is_irq ? 64'h080 : 64'h000;
            exc_target_pc = vbar_el1 + vec_off;
        end else if (eret_valid) begin
            exc_target_pc = elr_el1;
        end else begin
            exc_target_pc = 64'd0;
        end
    end

    always_ff @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            pstate        <= 32'h4000_03C5; // EL1h, DAIF masked, Z=1
            vbar_el1      <= 64'd0;
            elr_el1       <= 64'd0;
            spsr_el1      <= 64'd0;
            esr_el1       <= 64'd0;
            far_el1       <= 64'd0;
            sctlr_el1     <= 64'd0;
            tpidr_el0     <= 64'd0;
            tpidr_el1     <= 64'd0;
            cntp_ctl_el0  <= 64'd0;
            cntp_cval_el0 <= 64'd0;
        end else if (exc_valid) begin
            spsr_el1 <= {32'd0, pstate};
            elr_el1  <= exc_pc;
            far_el1  <= exc_far;
            if (!exc_is_irq)
                esr_el1 <= {32'd0, exc_ec, 1'b1, exc_iss};
            pstate   <= (pstate & ~32'h0000_03CF) | 32'h0000_03C5; // EL1h, mask DAIF
        end else if (eret_valid) begin
            pstate <= spsr_el1[31:0];
        end else if (sys_wen) begin
            case (sys_key)
                16'hC080: sctlr_el1     <= sys_wdata;
                16'hC200: spsr_el1      <= sys_wdata;
                16'hC201: elr_el1       <= sys_wdata;
                16'hC290: esr_el1       <= sys_wdata;
                16'hC300: far_el1       <= sys_wdata;
                16'hC600: vbar_el1      <= sys_wdata;
                16'hC684: tpidr_el1     <= sys_wdata;
                16'hDE82: tpidr_el0     <= sys_wdata;
                16'hDF11: cntp_ctl_el0  <= sys_wdata & 64'd3;
                16'hDF12: cntp_cval_el0 <= sys_wdata;
                default: ;
            endcase
        end
    end
endmodule
