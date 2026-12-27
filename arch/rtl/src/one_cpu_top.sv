// one_cpu_top: placeholder. Replace this module with your CPU, keeping the ports
// (docs/labs/rtl/rtl-01.md, docs/spec/rtl-interface.md). The testbench reports every
// RTL test as "to do" while this placeholder calls one_unimplemented().
module one_cpu_top #(parameter int VLEN = 128) (
    input logic clk,
    input logic rst_n
);
`include "one_dpi.svh"

    initial one_unimplemented();
endmodule
