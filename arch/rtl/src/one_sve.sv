// rtl-10: Scalable SVE2 integer vector unit (parameterized VL, predicated lanes).
module one_sve #(
    parameter int VL_BITS = 256
) (
    input  logic [VL_BITS-1:0]    a,
    input  logic [VL_BITS-1:0]    b,
    input  logic [VL_BITS/32-1:0] pg,   // 1 predicate bit per 32-bit lane
    input  logic [2:0]            op,   // 0=ADD, 1=SUB, 2=AND, 3=ORR, 4=EOR, 5=MUL
    output logic [VL_BITS-1:0]    y
);
    localparam int LANES = VL_BITS / 32;
    genvar i;
    generate
        for (i = 0; i < LANES; i = i + 1) begin : lane
            logic [31:0] la, lb, ly;
            assign la = a[i*32 +: 32];
            assign lb = b[i*32 +: 32];
            always_comb begin
                if (!pg[i]) begin
                    ly = la; // merging predication
                end else begin
                    case (op)
                        3'd0: ly = la + lb;
                        3'd1: ly = la - lb;
                        3'd2: ly = la & lb;
                        3'd3: ly = la | lb;
                        3'd4: ly = la ^ lb;
                        3'd5: ly = la * lb;
                        default: ly = la;
                    endcase
                end
            end
            assign y[i*32 +: 32] = ly;
        end
    endgenerate
endmodule
