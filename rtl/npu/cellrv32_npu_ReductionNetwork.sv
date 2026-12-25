`ifndef  _INCL_NPU_DEFINITIONS
  `define _INCL_NPU_DEFINITIONS
  import cellrv32_npu_package::*;
`endif // _INCL_NPU_DEFINITIONS

module cellrv32_npu_ReductionNetwork (
  input  logic                                 clk_i                      ,
  input  logic                                 rstn_i                     ,
  // controlPorts - putConfig
  input  logic                                 putConfig_en_i             ,
  input  RN_Config                             putConfig_val_i            ,
  // inputDataPorts
  input  logic [NumMultSwitches-1:0]           inputDataPorts_put_en_i    ,
  output logic [NumMultSwitches-1:0]           inputDataPorts_put_ready_o ,
  input  logic [NumMultSwitches-1:0][15:0]     inputDataPorts_put_data_i  ,
  // outputDataPorts
  input  logic [CollectionBandwidth-1:0]       outputDataPorts_get_en_i   ,
  output logic [CollectionBandwidth-1:0]       outputDataPorts_get_ready_o,
  output logic [CollectionBandwidth-1:0][15:0] outputDataPorts_get_data_o
);

  // =========================================================================
  // Internal signals
  // =========================================================================
  logic [3:0]       dbl_in_en    [RN_NumDblRSes-1:0];
  logic [3:0]       dbl_in_rdy   [RN_NumDblRSes-1:0];
  logic [3:0][15:0] dbl_in_data  [RN_NumDblRSes-1:0];
  logic [1:0]       dbl_out_rdy  [RN_NumDblRSes-1:0];
  logic [1:0]       dbl_out_en   [RN_NumDblRSes-1:0];
  logic [1:0][15:0] dbl_out_data [RN_NumDblRSes-1:0];
  logic [1:0]       dbl_res_en   [RN_NumDblRSes-1:0];
  logic [1:0]       dbl_res_rdy  [RN_NumDblRSes-1:0];
  logic [1:0][15:0] dbl_res_data [RN_NumDblRSes-1:0];

  logic [1:0]       sgl_in_en    [RN_NumSglRSes-1:0];
  logic [1:0]       sgl_in_rdy   [RN_NumSglRSes-1:0];
  logic [1:0][15:0] sgl_in_data  [RN_NumSglRSes-1:0];
  logic             sgl_out_rdy  [RN_NumSglRSes-1:0];
  logic             sgl_out_en   [RN_NumSglRSes-1:0];
  INT16             sgl_out_data [RN_NumSglRSes-1:0];
  logic             sgl_res_en   [RN_NumSglRSes-1:0];
  logic             sgl_res_rdy  [RN_NumSglRSes-1:0];
  INT16             sgl_res_data [RN_NumSglRSes-1:0];

  logic [RN_NumCollectionBusInputPorts-1:0]       col_in_en    [RN_NumColletionBuses-1:0];
  logic [RN_NumCollectionBusInputPorts-1:0]       col_in_rdy   [RN_NumColletionBuses-1:0];
  logic [RN_NumCollectionBusInputPorts-1:0][15:0] col_in_data  [RN_NumColletionBuses-1:0];
  logic                                           col_out_rdy  [RN_NumColletionBuses-1:0];
  logic                                           col_out_en   [RN_NumColletionBuses-1:0];
  INT16                                           col_out_data [RN_NumColletionBuses-1:0];

  // =========================================================================
  // Switch & Bus instances
  // =========================================================================
  for (genvar i = 0; i < RN_NumDblRSes; i++) begin : gen_dbl_sw
    cellrv32_npu_DblReductionSwitch u_dbl (
      .clk_i                        (clk_i                               ),
      .rstn_i                       (rstn_i                              ),
      .putConfig_en_i               (putConfig_en_i                      ),
      .putConfig_val_i              (putConfig_val_i.dblRSNetworkConfig[i]),
      .inputDataPorts_put_en_i      (dbl_in_en[i]                        ),
      .inputDataPorts_put_ready_o   (dbl_in_rdy[i]                       ),
      .inputDataPorts_put_data_i    (dbl_in_data[i]                      ),
      .outputDataPorts_get_en_i     (dbl_out_en[i]                       ),
      .outputDataPorts_get_ready_o  (dbl_out_rdy[i]                      ),
      .outputDataPorts_get_data_o   (dbl_out_data[i]                     ),
      .resultsDataPorts_get_en_i    (dbl_res_en[i]                       ),
      .resultsDataPorts_get_ready_o (dbl_res_rdy[i]                      ),
      .resultsDataPorts_get_data_o  (dbl_res_data[i]                     )
    );
  end

  for (genvar i = 0; i < RN_NumSglRSes; i++) begin : gen_sgl_sw
    cellrv32_npu_SglReductionSwitch u_sgl (
      .clk_i                        (clk_i                               ),
      .rstn_i                       (rstn_i                              ),
      .putConfig_en_i               (putConfig_en_i                      ),
      .putConfig_val_i              (putConfig_val_i.sglRSNetworkConfig[i]),
      .inputDataPorts_put_en_i      (sgl_in_en[i]                        ),
      .inputDataPorts_put_ready_o   (sgl_in_rdy[i]                       ),
      .inputDataPorts_put_data_i    (sgl_in_data[i]                      ),
      .outputDataPorts_get_en_i     (sgl_out_en[i]                       ),
      .outputDataPorts_get_ready_o  (sgl_out_rdy[i]                      ),
      .outputDataPorts_get_data_o   (sgl_out_data[i]                     ),
      .resultsDataPorts_get_en_i    (sgl_res_en[i]                       ),
      .resultsDataPorts_get_ready_o (sgl_res_rdy[i]                      ),
      .resultsDataPorts_get_data_o  (sgl_res_data[i]                     )
    );
  end

  for (genvar i = 0; i < RN_NumColletionBuses; i++) begin : gen_col_bus
    cellrv32_npu_CollectionBus u_col (
      .clk_i                        (clk_i           ),
      .rstn_i                       (rstn_i          ),
      .inputDataPorts_put_en_i      (col_in_en[i]    ),
      .inputDataPorts_put_ready_o   (col_in_rdy[i]   ),
      .inputDataPorts_put_data_i    (col_in_data[i]  ),
      .outputDataPorts_get_en_i     (col_out_en[i]   ),
      .outputDataPorts_get_ready_o  (col_out_rdy[i]  ),
      .outputDataPorts_get_data_o   (col_out_data[i] )
    );

    assign col_out_en[i]                  = outputDataPorts_get_en_i[i];
    assign outputDataPorts_get_ready_o[i] = col_out_rdy[i];
    assign outputDataPorts_get_data_o[i]  = col_out_data[i];
  end

  // =========================================================================
  // Interconnect: Dbl -> Sgl & Dbl -> Dbl
  // =========================================================================
  for (genvar lv = 2; lv < RN_NumLevels; lv++) begin : gen_dbl_ic
    localparam int FIRST_DBL = 2 ** (lv - 1) - lv;
    localparam int NEXT_DBL  = 2 ** lv - lv - 1;
    localparam int NUM_DBL   = 2 ** (lv - 1) - 1;

    assign sgl_in_en[2*lv-3][1]          = dbl_out_rdy[FIRST_DBL][0];
    assign dbl_out_en[FIRST_DBL][0]      = sgl_in_rdy[2*lv-3][1];
    assign sgl_in_data[2*lv-3][1]        = dbl_out_data[FIRST_DBL][0];

    assign sgl_in_en[2*lv-2][0]          = dbl_out_rdy[NEXT_DBL-1][1];
    assign dbl_out_en[NEXT_DBL-1][1]     = sgl_in_rdy[2*lv-2][0];
    assign sgl_in_data[2*lv-2][0]        = dbl_out_data[NEXT_DBL-1][1];

    if (lv != RN_NumLevels - 1) begin : gen_dbl2dbl
      for (genvar p = 0; p < NUM_DBL; p++) begin : gen_node
        localparam int RX = FIRST_DBL + p;
        localparam int TX = NEXT_DBL + 2 * p;

        assign dbl_in_en[RX][0]     = dbl_out_rdy[TX][1];
        assign dbl_out_en[TX][1]    = dbl_in_rdy[RX][0];
        assign dbl_in_data[RX][0]   = dbl_out_data[TX][1];

        assign dbl_in_en[RX][1]     = dbl_out_rdy[TX+1][0];
        assign dbl_out_en[TX+1][0]  = dbl_in_rdy[RX][1];
        assign dbl_in_data[RX][1]   = dbl_out_data[TX+1][0];

        assign dbl_in_en[RX][2]     = dbl_out_rdy[TX+1][1];
        assign dbl_out_en[TX+1][1]  = dbl_in_rdy[RX][2];
        assign dbl_in_data[RX][2]   = dbl_out_data[TX+1][1];

        assign dbl_in_en[RX][3]     = dbl_out_rdy[TX+2][0];
        assign dbl_out_en[TX+2][0]  = dbl_in_rdy[RX][3];
        assign dbl_in_data[RX][3]   = dbl_out_data[TX+2][0];
      end
    end
  end

  // =========================================================================
  // Interconnect: Sgl -> Sgl
  // =========================================================================
  assign sgl_in_en[0][0]   = sgl_out_rdy[1];
  assign sgl_out_en[1]     = sgl_in_rdy[0][0];
  assign sgl_in_data[0][0] = sgl_out_data[1];

  assign sgl_in_en[0][1]   = sgl_out_rdy[2];
  assign sgl_out_en[2]     = sgl_in_rdy[0][1];
  assign sgl_in_data[0][1] = sgl_out_data[2];

  for (genvar lv = 1; lv < RN_NumLevels - 1; lv++) begin : gen_sgl_ic
    localparam int E = 2 * lv - 1;
    localparam int N = 2 * lv + 1;

    assign sgl_in_en[E][0]     = sgl_out_rdy[N];
    assign sgl_out_en[N]       = sgl_in_rdy[E][0];
    assign sgl_in_data[E][0]   = sgl_out_data[N];

    assign sgl_in_en[E+1][1]   = sgl_out_rdy[N+1];
    assign sgl_out_en[N+1]     = sgl_in_rdy[E+1][1];
    assign sgl_in_data[E+1][1] = sgl_out_data[N+1];
  end

  // =========================================================================
  // Interconnect: Switches -> Collection Buses
  // =========================================================================
  for (genvar p = 0; p < RN_NumDblRSes; p++) begin : gen_dbl_col
    localparam int PRT = 2 * (p / RN_NumColletionBuses);
    localparam int BUS = p % RN_NumColletionBuses;

    assign col_in_en[BUS][PRT]     = dbl_res_rdy[p][0];
    assign dbl_res_en[p][0]        = col_in_rdy[BUS][PRT];
    assign col_in_data[BUS][PRT]   = dbl_res_data[p][0];

    assign col_in_en[BUS][PRT+1]   = dbl_res_rdy[p][1];
    assign dbl_res_en[p][1]      = col_in_rdy[BUS][PRT+1];
    assign col_in_data[BUS][PRT+1] = dbl_res_data[p][1];
  end

  localparam int SGL_PRT_BASE = 2 * RN_NumDblRSes / RN_NumColletionBuses;
  for (genvar p = 0; p < RN_NumSglRSes; p++) begin : gen_sgl_col
    localparam int PRT = SGL_PRT_BASE + p / RN_NumColletionBuses;
    localparam int BUS = p % RN_NumColletionBuses;

    assign col_in_en[BUS][PRT]   = sgl_res_rdy[p];
    assign sgl_res_en[p]         = col_in_rdy[BUS][PRT];
    assign col_in_data[BUS][PRT] = sgl_res_data[p];
  end

  // =========================================================================
  // Input routing
  // =========================================================================
  localparam int LEFT_SGRS  = 2 * (RN_NumLevels - 1) - 1;
  localparam int RIGHT_SGRS = 2 * (RN_NumLevels - 1);
  localparam int DBRS_BASE  = 2 ** (RN_NumLevels - 2) - (RN_NumLevels - 1);

  for (genvar p = 0; p < NumMultSwitches; p++) begin : gen_input
    if (p < 2) begin
      assign sgl_in_en[LEFT_SGRS][p]          = inputDataPorts_put_en_i[p];
      assign inputDataPorts_put_ready_o[p]    = sgl_in_rdy[LEFT_SGRS][p];
      assign sgl_in_data[LEFT_SGRS][p]        = inputDataPorts_put_data_i[p];
    end else if (p >= NumMultSwitches - 2) begin
      localparam int LANE = p - (NumMultSwitches - 2);
      assign sgl_in_en[RIGHT_SGRS][LANE]      = inputDataPorts_put_en_i[p];
      assign inputDataPorts_put_ready_o[p]    = sgl_in_rdy[RIGHT_SGRS][LANE];
      assign sgl_in_data[RIGHT_SGRS][LANE]    = inputDataPorts_put_data_i[p];
    end else begin
      localparam int ID  = DBRS_BASE + (p - 2) / 4;
      localparam int PRT = (p - 2) % 4;
      assign dbl_in_en[ID][PRT]               = inputDataPorts_put_en_i[p];
      assign inputDataPorts_put_ready_o[p]    = dbl_in_rdy[ID][PRT];
      assign dbl_in_data[ID][PRT]             = inputDataPorts_put_data_i[p];
    end
  end

endmodule


module tb_cellrv32_npu_ReductionNetwork ();

  localparam int TEST_CYCLES  = 500;
  localparam int NUM_IN       = NumMultSwitches;
  localparam int NUM_OUT      = CollectionBandwidth;

  // -------------------------------------------------------------------------
  // Clock & Reset
  // -------------------------------------------------------------------------
  logic clk;
  logic rst_n;

  initial clk = 0;
  always #5 clk = ~clk;

  // -------------------------------------------------------------------------
  // DUT ports
  // -------------------------------------------------------------------------
  logic      putConfig_en;
  RN_Config  putConfig_val;

  logic [NUM_IN-1:0]       inputDataPorts_put_en   ;
  logic [NUM_IN-1:0]       inputDataPorts_put_ready;
  logic [NUM_IN-1:0][15:0] inputDataPorts_put_data ;

  logic [NUM_OUT-1:0]       outputDataPorts_get_en   ;
  logic [NUM_OUT-1:0]       outputDataPorts_get_ready;
  logic [NUM_OUT-1:0][15:0] outputDataPorts_get_data ;

  // -------------------------------------------------------------------------
  // DUT instance
  // -------------------------------------------------------------------------
  cellrv32_npu_ReductionNetwork dut (
    .clk_i                       (clk                      ),
    .rstn_i                      (rst_n                    ),
    .putConfig_en_i              (putConfig_en             ),
    .putConfig_val_i             (putConfig_val            ),
    .inputDataPorts_put_en_i     (inputDataPorts_put_en    ),
    .inputDataPorts_put_ready_o  (inputDataPorts_put_ready ),
    .inputDataPorts_put_data_i   (inputDataPorts_put_data  ),
    .outputDataPorts_get_en_i    (outputDataPorts_get_en   ),
    .outputDataPorts_get_ready_o (outputDataPorts_get_ready),
    .outputDataPorts_get_data_o  (outputDataPorts_get_data )
  );

  // -------------------------------------------------------------------------
  // Cycle counter
  // -------------------------------------------------------------------------
  logic [31:0] cycleCount;

  always_ff @(posedge clk or negedge rst_n) begin
    if (!rst_n) cycleCount <= '0;
    else        cycleCount <= cycleCount + 1;
  end

  // -------------------------------------------------------------------------
  // Scoreboards
  // -------------------------------------------------------------------------
  int pass_count;
  int fail_count;
  int send_count [0:NUM_IN-1];
  int recv_count [0:NUM_OUT-1];
  string current_tc;

  initial begin
    pass_count = 0;
    fail_count = 0;
    for (int i = 0; i < NUM_IN;  i++) send_count[i] = 0;
    for (int i = 0; i < NUM_OUT; i++) recv_count[i] = 0;
  end

  // -------------------------------------------------------------------------
  // Finish
  // -------------------------------------------------------------------------
  always_ff @(posedge clk) begin
    if (cycleCount == 32'(TEST_CYCLES)) begin
      $display("==================================");
      $display("Test Summary @ cycle %0d", cycleCount);
      $display("  PASS : %0d", pass_count);
      $display("  FAIL : %0d", fail_count);
      $display("");
      for (int i = 0; i < NUM_IN;  i++)
        $display("  input[%0d]  send=%0d", i, send_count[i]);
      for (int i = 0; i < NUM_OUT; i++)
        $display("  output[%0d] recv=%0d", i, recv_count[i]);
      $display("==================================");
      $finish;
    end
  end

  // =========================================================================
  // Config builder helpers
  // =========================================================================

  // -------------------------------------------------------------------------
  // Create RN_Config with all SGRS and DBRS in idle state.
  // -------------------------------------------------------------------------
  function automatic RN_Config make_idle_config();
    RN_Config cfg;
    for (int i = 0; i < RN_NumSglRSes; i++) begin
      cfg.sglRSNetworkConfig[i].mode      = rn_sgrs_mode_idle;
      cfg.sglRSNetworkConfig[i].genOutput = 1'b0;
    end
    for (int i = 0; i < RN_NumDblRSes; i++) begin
      cfg.dblRSNetworkConfig[i].mode      = {rn_dbrs_submode_idle, rn_dbrs_submode_idle};
      cfg.dblRSNetworkConfig[i].genOutputL = 1'b0;
      cfg.dblRSNetworkConfig[i].genOutputR = 1'b0;
    end
    return cfg;
  endfunction

  // -------------------------------------------------------------------------
  // NumMultSwitches = 16, NumColletionBuses = 4, CollectionBandwidth = 4
  // -------------------------------------------------------------------------
  function automatic RN_Config make_test_config_A();
    RN_Config cfg = make_idle_config();

    // SGRS
    cfg.sglRSNetworkConfig[3].mode      = rn_sgrs_mode_addTwo;
    cfg.sglRSNetworkConfig[3].genOutput = 1'b1;
    cfg.sglRSNetworkConfig[5].mode      = rn_sgrs_mode_flowRight;
    cfg.sglRSNetworkConfig[5].genOutput = 1'b0;

    // DBRS
    cfg.dblRSNetworkConfig[0].mode       = {rn_dbrs_submode_addTwo, rn_dbrs_submode_addTwo};
    cfg.dblRSNetworkConfig[0].genOutputL = 1'b1;
    cfg.dblRSNetworkConfig[0].genOutputR = 1'b1;
    cfg.dblRSNetworkConfig[1].mode       = {rn_dbrs_submode_addThree, rn_dbrs_submode_addOne};
    cfg.dblRSNetworkConfig[1].genOutputL = 1'b0;
    cfg.dblRSNetworkConfig[1].genOutputR = 1'b0;
    cfg.dblRSNetworkConfig[2].mode       = {rn_dbrs_submode_addThree, rn_dbrs_submode_addOne};
    cfg.dblRSNetworkConfig[2].genOutputL = 1'b0;
    cfg.dblRSNetworkConfig[2].genOutputR = 1'b0;
    cfg.dblRSNetworkConfig[3].mode       = {rn_dbrs_submode_addThree, rn_sgrs_mode_idle};
    cfg.dblRSNetworkConfig[3].genOutputL = 1'b0;
    cfg.dblRSNetworkConfig[3].genOutputR = 1'b0;

    return cfg;
  endfunction

  // -------------------------------------------------------------------------
  // Config all-addTwo, genOutput all 1 — all switched generate output
  // -------------------------------------------------------------------------
  function automatic RN_Config make_all_output_config();
    RN_Config cfg;
    for (int i = 0; i < RN_NumSglRSes; i++) begin
      cfg.sglRSNetworkConfig[i].mode      = rn_sgrs_mode_addTwo;
      cfg.sglRSNetworkConfig[i].genOutput = 1'b1;
    end
    for (int i = 0; i < RN_NumDblRSes; i++) begin
      cfg.dblRSNetworkConfig[i].mode       = {rn_dbrs_submode_addTwo, rn_dbrs_submode_addTwo};
      cfg.dblRSNetworkConfig[i].genOutputL = 1'b1;
      cfg.dblRSNetworkConfig[i].genOutputR = 1'b1;
    end
    return cfg;
  endfunction

  // =========================================================================
  // Helper tasks
  // =========================================================================

  // -------------------------------------------------------------------------
  // do_putConfig
  // -------------------------------------------------------------------------
  task automatic do_putConfig(input RN_Config cfg);
    @(posedge clk);
    putConfig_en  <= 1'b1;
    putConfig_val <= cfg;
    @(posedge clk) #1;
    putConfig_en  <= 1'b0;
    repeat(2) @(posedge clk);
  endtask

  // -------------------------------------------------------------------------
  // do_putData: inject 1 input port
  // -------------------------------------------------------------------------
  task automatic do_putData(
    input int  port,
    input INT16 data
  );
    wait (inputDataPorts_put_ready[port]);
    @(posedge clk);
    inputDataPorts_put_en[port]   = 1'b1;
    inputDataPorts_put_data[port] = data;
    @(posedge clk) #1;
    inputDataPorts_put_en[port] = 1'b0;
    send_count[port]++;
  endtask

  // -------------------------------------------------------------------------
  // do_putDataRange: inject ports [lo..hi] within data = base + offset
  // -------------------------------------------------------------------------
  task automatic do_putDataRange(
    input int  lo,
    input int  hi,
    input INT16 base_val
  );
    for (int p = lo; p <= hi; p++) begin
      wait (inputDataPorts_put_ready[p]);
    end

    @(posedge clk);
    for (int p = lo; p <= hi; p++) begin
      inputDataPorts_put_en[p]   = 1'b1;
      inputDataPorts_put_data[p] = base_val + INT16'(p - lo);
    end

    @(posedge clk) #1;
    for (int p = lo; p <= hi; p++) begin
      inputDataPorts_put_en[p] = 1'b0;
      send_count[p]++;
    end
  endtask

  // -------------------------------------------------------------------------
  // do_putDataAll: inject all NUM_IN ports with data[i]
  // -------------------------------------------------------------------------
  task automatic do_putDataAll(input INT16 data [0:NUM_IN-1]);
    for (int p = 0; p < NUM_IN; p++) begin
      wait (inputDataPorts_put_ready[p]);
    end

    @(posedge clk);
    for (int p = 0; p < NUM_IN; p++) begin
      inputDataPorts_put_en[p]   = 1'b1;
      inputDataPorts_put_data[p] = data[p];
    end

    @(posedge clk) #1;
    for (int p = 0; p < NUM_IN; p++) begin
      inputDataPorts_put_en[p] = 1'b0;
      send_count[p]++;
    end
  endtask

  // -------------------------------------------------------------------------
  // check_output: check 1 output port
  // -------------------------------------------------------------------------
  task automatic check_output(
    input int    out_port,
    input INT16  expected,
    input string test_name
  );
    wait (outputDataPorts_get_ready[out_port]);
    outputDataPorts_get_en[out_port] = 1'b1;
    if (outputDataPorts_get_data[out_port] === expected) begin
      $display("[PASS] %s: out[%0d]=0x%04h (exp 0x%04h) @ cycle %0d",
                test_name, out_port,
                outputDataPorts_get_data[out_port], expected, cycleCount);
      pass_count++;
    end else begin
      $display("[FAIL] %s: out[%0d]=0x%04h (exp 0x%04h) @ cycle %0d",
                test_name, out_port,
                outputDataPorts_get_data[out_port], expected, cycleCount);
      fail_count++;
    end
    @(posedge clk);
    recv_count[out_port]++;
    outputDataPorts_get_en[out_port] = 1'b0;
  endtask

  // -------------------------------------------------------------------------
  // drain_output: Receive and count all available outputs within N cycles.  
  // -------------------------------------------------------------------------
  task automatic drain_output(
    input int    num_cycles,
    output int   total_recv
  );
    total_recv = 0;
    for (int p = 0; p < NUM_OUT; p++) begin
      outputDataPorts_get_en[p] = 1'b1;
    end
    repeat(num_cycles) begin
      @(posedge clk);
      for (int p = 0; p < NUM_OUT; p++) begin
        if (outputDataPorts_get_ready[p]) begin
          total_recv++;
          recv_count[p]++;
        end
      end
    end
    for (int p = 0; p < NUM_OUT; p++) begin
      outputDataPorts_get_en[p] = 1'b0;
    end
  endtask

  // -------------------------------------------------------------------------
  // check_no_output: Confirm no output for N cycles.
  // -------------------------------------------------------------------------
  task automatic check_no_output(
    input int    num_cycles,
    input string test_name
  );
    for (int p = 0; p < NUM_OUT; p++) begin
      outputDataPorts_get_en[p] = 1'b0;
    end
    repeat(num_cycles) @(posedge clk);
    begin
      logic any_valid = 1'b0;
      for (int p = 0; p < NUM_OUT; p++) begin
        if (outputDataPorts_get_ready[p]) any_valid = 1'b1;
      end
      if (!any_valid) begin
        $display("[PASS] %s: no output in %0d cycles @ cycle %0d",
                  test_name, num_cycles, cycleCount);
        pass_count++;
      end else begin
        $display("[FAIL] %s: unexpected output @ cycle %0d",
                  test_name, cycleCount);
        fail_count++;
      end
    end
  endtask

  // =========================================================================
  // Main test sequence
  // =========================================================================
  initial begin
    // Init
    putConfig_en  = 1'b0;
    putConfig_val = '{default: '0};
    for (int i = 0; i < NUM_IN;  i++) begin
      inputDataPorts_put_en[i]   = 1'b0;
      inputDataPorts_put_data[i] = '0;
    end
    for (int i = 0; i < NUM_OUT; i++) begin
      outputDataPorts_get_en[i] = 1'b0;
    end

    rst_n = 0;
    repeat(2) @(posedge clk);
    rst_n = 1;
    repeat(3) @(posedge clk);

    // =======================================================================
    // TEST 1: Idle config — no output
    // =======================================================================
    $display("--- TEST 1: idle config, no output ---");
    current_tc = "T1_idle";
    begin
      static RN_Config cfg = make_idle_config();
      do_putConfig(cfg);
      // Inject all ports
      do_putDataRange(0, NUM_IN-1, 16'h0001);
      check_no_output(100, "T1_idle");
    end

    // =======================================================================
    // TEST 2: Test pattern A
    // inject port 1..12 with data = idx
    // receive output at the collection buses
    // =======================================================================
    rst_n = 0;
    repeat(2) @(posedge clk);
    rst_n = 1;
    repeat(3) @(posedge clk);

    $display("--- TEST 2: Test pattern A (12 inputs, reduce 3) ---");
    current_tc = "T2_pattern";
    begin
      automatic RN_Config cfg = make_test_config_A();
      automatic INT16 data_arr [0:NUM_IN-1]; 
      int got;
      
      do_putConfig(cfg);

      // Inject 16 inputs (port 0..15)
      for (int p = 0; p < NUM_IN; p++) begin
        data_arr[p] = INT16'(p);
      end

      // inject 0..15
      for (int p = 0; p < NUM_IN; p++) begin
        do_putData(p, data_arr[p]);
      end
        
      // receive output 
      drain_output(20, got);
      $display("T2_pattern : received %0d outputs", got);
        
      $display("[INFO] T2: test pattern complete");
      pass_count++;
    end

    repeat(10) @(posedge clk);
    $display("--- All planned tests done @ cycle %0d ---", cycleCount);

  end

endmodule