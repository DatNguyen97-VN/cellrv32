// ##################################################################################################
// # << CELLRV32 - CPU Floating-Point Register File (RISC-V "F" extension: f0..f31) >>              #
// # 32x32-bit, synchronous read (same timing as the integer register file), 3 read ports,          #
// # 1 write port. f0 is a normal register (NOT hardwired to zero).                                 #
// ##################################################################################################

`ifndef  _INCL_DEFINITIONS
  `define _INCL_DEFINITIONS
  import cellrv32_package::*;
`endif // _INCL_DEFINITIONS

module cellrv32_cpu_fregfile #(
    parameter int XLEN = 32
) (
    input logic      clk_i,
    input logic      rstn_i,
    input ctrl_bus_t ctrl_i,  // main control bus
    /* write-back data */
    input logic [XLEN-1:0] alu_i, // FPU result (fcvt.s.w, fmv.w.x, arithmetic, ...)
    input logic [XLEN-1:0] mem_i, // memory read data (FLW)
    /* read data */
    output logic [XLEN-1:0] frs1_o,
    output logic [XLEN-1:0] frs2_o,
    output logic [XLEN-1:0] frs3_o
);
    logic [XLEN-1:0] freg_file [31:0];
    logic [XLEN-1:0] wdata;

    assign wdata = (ctrl_i.rf_mux == rf_mux_mem_c) ? mem_i : alu_i;

    always_ff @( posedge clk_i ) begin : frf_access
        if (ctrl_i.frf_wb_en) begin
            freg_file[ctrl_i.rf_rd] <= wdata;
        end
        frs1_o <= freg_file[ctrl_i.rf_rs1];
        frs2_o <= freg_file[ctrl_i.rf_rs2];
        frs3_o <= freg_file[ctrl_i.rf_rs3];
    end : frf_access
endmodule
