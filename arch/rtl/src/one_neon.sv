// rtl-09: 128-bit NEON integer SIMD execution unit (4x32-bit lanes).
module one_neon (
    input  logic [127:0] a,
    input  logic [127:0] b,
    input  logic [2:0]   op, // 0=ADD, 1=SUB, 2=AND, 3=ORR, 4=EOR, 5=MUL
    output logic [127:0] y
);
    genvar i;
    generate
        for (i = 0; i < 4; i = i + 1) begin : lane
            logic [31:0] la, lb, ly;
            assign la = a[i*32 +: 32];
            assign lb = b[i*32 +: 32];
            always_comb begin
                case (op)
                    3'd0: ly = la + lb;
                    3'd1: ly = la - lb;
                    3'd2: ly = la & lb;
                    3'd3: ly = la | lb;
                    3'd4: ly = la ^ lb;
                    3'd5: ly = la * lb;
                    default: ly = 32'd0;
                endcase
            end
            assign y[i*32 +: 32] = ly;
        end
    endgenerate
endmodule
