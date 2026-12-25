`ifndef  _INCL_DEFINITIONS
  `define _INCL_DEFINITIONS
  import cellrv32_npu_package::*;
`endif // _INCL_DEFINITIONS

module cellrv32_npu_MultiplierNetwork (
  input  logic                             clk_i          ,
  input  logic                             rstn_i         ,
  // putData
  input  logic [NumMultSwitches-1:0]       putData_en_i   ,
  output logic [NumMultSwitches-1:0]       putData_rdy_o  ,
  input  logic [NumMultSwitches-1:0][15:0] putData_val_i  ,
  // getData
  input  logic [NumMultSwitches-1:0]       getData_en_i   ,
  output logic [NumMultSwitches-1:0]       getData_rdy_o  ,
  output logic [NumMultSwitches-1:0][15:0] getData_val_o  ,
  // putConfig
  input  logic                             putConfig_en_i ,
  output logic                             putConfig_rdy_o,
  input  MN_Config                         putConfig_val_i,
  input  logic [31:0]                      putConfig_numAct_i
);
  // forward links: element [i] enters switch i
  logic [NumMultSwitches:0]       fwd_rdy;
  logic [NumMultSwitches:0][15:0] fwd_val;

  // no producer for the first switch
  assign fwd_rdy[0] = 1'b0;
  assign fwd_val[0] = '0;

  // config: only active switches take part, all of them in the same cycle
  logic [NumMultSwitches-1:0] active, cfg_rdy;

  always_comb begin
    for (int i = 0; i < NumMultSwitches; i++) active[i] = (i < putConfig_numAct_i);
  end

  assign putConfig_rdy_o = &(cfg_rdy | ~active);

  genvar sw;
  generate
    for (sw = 0; sw < NumMultSwitches; sw++) begin : gen_multSwitches
      MS_State     stateReg;
      MS_PSumCount pSumCounter;
      MS_IptSelect iptSel;
      MS_FwdSelect fwdSel;
      MS_ArgSelect argSel;
      logic        doCompute, compute_fire, psum_fire;

      // ================================================================
      // Configuration queue
      // ================================================================
      logic     cfg_load, cfg_notEmpty;
      MS_Config cfg_first;

      PipelineFifo #(
        .T     (MS_Config),
        .DEPTH (2        )
      ) incomingConfig (
        .clk_i       (clk_i                                        ),
        .rstn_i      (rstn_i                                       ),
        .enq_en_i    (putConfig_en_i & putConfig_rdy_o & active[sw]),
        .notFull_o   (cfg_rdy[sw]                                  ),
        .enq_val_i   (putConfig_val_i[sw]                          ),
        .deq_en_i    (cfg_load                                     ),
        .notEmpty_o  (cfg_notEmpty                                 ),
        .first_val_o (cfg_first                                    )
      );

      assign cfg_load = (pSumCounter == '0) & cfg_notEmpty;

      // ================================================================
      // State and counter
      //   *_FIRST is left after the first COMPUTE,
      //   the counter counts partial sums taken out (getPSum)
      // ================================================================
      always_ff @(posedge clk_i or negedge rstn_i) begin
          if (!rstn_i) begin
              stateReg    <= MS_IDLE;
              pSumCounter <= '0;
          end else if (cfg_load) begin
              stateReg    <= cfg_first.state;
              pSumCounter <= cfg_first.psumCount;
          end else begin
              if (psum_fire) pSumCounter <= pSumCounter - 1'b1;
              if (compute_fire) begin
                  case (stateReg)
                      MS_RUN_LEDGE_FIRST : stateReg <= MS_RUN_LEDGE;
                      MS_RUN_MIDDLE_FIRST: stateReg <= MS_RUN_MIDDLE;
                      MS_RUN_REDGE_FIRST : stateReg <= MS_RUN_REDGE;
                      default            : ;
                  endcase
              end
          end
      end

      // ================================================================
      // Control decode
      // ================================================================
      always_comb begin : decode
          iptSel    = MS_IPT_NOTHING;
          fwdSel    = MS_FWD_NOTHING;
          argSel    = MS_ARG_NOTHING;
          doCompute = 1'b1;
          case (stateReg)
              MS_RUN_LEDGE_FIRST, MS_RUN_LEDGE, MS_RUN_MIDDLE_FIRST : begin
                  iptSel = MS_IPT_STREAM;
                  fwdSel = MS_FWD_INPUT;
                  argSel = MS_ARG_INPUT;
              end
              MS_RUN_MIDDLE : begin
                  fwdSel = MS_FWD_FWD;
                  argSel = MS_ARG_FWD;
              end
              MS_RUN_REDGE_FIRST : begin
                  iptSel = MS_IPT_STREAM;
                  argSel = MS_ARG_INPUT;
              end
              MS_RUN_REDGE : argSel = MS_ARG_FWD;
              MS_INIT_STEADY_VAL : begin
                  iptSel    = MS_IPT_STATIONARY;
                  doCompute = 1'b0;
              end
              default : doCompute = 1'b0; // MS_IDLE
          endcase
      end : decode

      // ================================================================
      // Data storage
      // ================================================================
      INT16 stationaryData;
      logic stream_notFull, stream_notEmpty, fwd_notEmpty;
      INT16 stream_first, fwd_first;
      logic psum_notFull, psum_notEmpty, fwd_notFull;
      INT16 alu_res;

      always_ff @(posedge clk_i or negedge rstn_i) begin
          if (!rstn_i) begin
              stationaryData <= '0;
          end else if (iptSel == MS_IPT_STATIONARY && putData_en_i[sw]) begin
              stationaryData <= putData_val_i[sw];
          end
      end

      assign putData_rdy_o[sw] = (iptSel == MS_IPT_STATIONARY) | ((iptSel == MS_IPT_STREAM) & stream_notFull);

      PipelineFifo #(
        .T     (INT16              ),
        .DEPTH (MS_IngressFifoDepth)
      ) streamData (
        .clk_i       (clk_i                                                        ),
        .rstn_i      (rstn_i                                                       ),
        .enq_en_i    (putData_en_i[sw] & (iptSel == MS_IPT_STREAM) & stream_notFull),
        .notFull_o   (stream_notFull                                               ),
        .enq_val_i   (putData_val_i[sw]                                            ),
        .deq_en_i    (compute_fire & (argSel == MS_ARG_INPUT)                      ),
        .notEmpty_o  (stream_notEmpty                                              ),
        .first_val_o (stream_first                                                 )
      );

      PipelineFifo #(
        .T     (INT16          ),
        .DEPTH (MS_FwdFifoDepth)
      ) fwdData (
        .clk_i       (clk_i                                ),
        .rstn_i      (rstn_i                               ),
        .enq_en_i    (fwd_rdy[sw] & fwd_notFull            ),
        .notFull_o   (fwd_notFull                          ),
        .enq_val_i   (fwd_val[sw]                          ),
        .deq_en_i    (compute_fire & (argSel == MS_ARG_FWD)),
        .notEmpty_o  (fwd_notEmpty                         ),
        .first_val_o (fwd_first                            )
      );

      PipelineFifo #(
        .T     (INT16           ),
        .DEPTH (MS_PSumFifoDepth)
      ) pSumData (
        .clk_i       (clk_i            ),
        .rstn_i      (rstn_i           ),
        .enq_en_i    (compute_fire     ),
        .notFull_o   (psum_notFull     ),
        .enq_val_i   (alu_res          ),
        .deq_en_i    (psum_fire        ),
        .notEmpty_o  (psum_notEmpty    ),
        .first_val_o (getData_val_o[sw])
      );

      // ================================================================
      // Compute
      // ================================================================
      assign compute_fire = doCompute
                          & (pSumCounter != '0)                             // work left
                          & (((argSel == MS_ARG_INPUT) & stream_notEmpty) |
                             ((argSel == MS_ARG_FWD)   & fwd_notEmpty))     // argument valid
                          & psum_notFull;

      cellrv32_npu_multiplier alu_inst (
          .clk_i      (clk_i                                             ),
          .rstn_i     (rstn_i                                            ),
          .argA_i     (stationaryData                                    ),
          .argB_i     ((argSel == MS_ARG_FWD) ? fwd_first : stream_first ),
          .resValue_o (alu_res                                           )
      );

      // ================================================================
      // Outputs and forward link to the next switch
      // ================================================================
      assign getData_rdy_o[sw] = (pSumCounter != '0) & psum_notEmpty;
      assign psum_fire     = getData_en_i[sw] & getData_rdy_o[sw];

      assign fwd_rdy[sw+1] = ((fwdSel == MS_FWD_INPUT) & stream_notEmpty) | ((fwdSel == MS_FWD_FWD)   & fwd_notEmpty);
      assign fwd_val[sw+1] = (fwdSel == MS_FWD_FWD) ? fwd_first : stream_first;
    end : gen_multSwitches
  endgenerate

endmodule

// ================================================================
// Testbench
// ================================================================

module tb_cellrv32_npu_MultiplierNetwork;
  logic clk = 0, rst_n = 0;
  always #5 clk = ~clk;

  logic [NumMultSwitches-1:0]       putData_en = '0, putData_rdy, getData_en = '0, getData_rdy;
  logic [NumMultSwitches-1:0][15:0] putData_val = '0, getData_val;
  logic                             putConfig_en = 0, putConfig_rdy;
  MN_Config                         cfg;
  logic [31:0]                      numAct = 0;
  logic [15:0]                      weight [NumMultSwitches];
  int pass_count = 0, fail_count = 0;

  cellrv32_npu_MultiplierNetwork dut (
    .clk_i(clk), .rstn_i(rst_n),
    .putData_en_i(putData_en), .putData_rdy_o(putData_rdy), .putData_val_i(putData_val),
    .getData_en_i(getData_en), .getData_rdy_o(getData_rdy), .getData_val_o(getData_val),
    .putConfig_en_i(putConfig_en), .putConfig_rdy_o(putConfig_rdy),
    .putConfig_val_i(cfg), .putConfig_numAct_i(numAct)
  );

  // all inputs are driven on the falling edge, the DUT samples on the rising edge
  task automatic reset();
    @(negedge clk); rst_n = 0;
    repeat (2) @(negedge clk); rst_n = 1;
  endtask

  task automatic set_cfg(input int sw, input MS_State s, input int count);
    cfg[sw] = '{state: s, psumCount: 16'(count)};
  endtask

  task automatic do_putConfig(input int n);
    @(negedge clk);
    numAct = n;
    #1; while (!putConfig_rdy) @(negedge clk);
    putConfig_en = 1;
    @(negedge clk); putConfig_en = 0;
    @(negedge clk);
  endtask

  task automatic do_putData(input int sw, input logic [15:0] d);
    @(negedge clk);
    while (!putData_rdy[sw]) @(negedge clk);
    putData_en[sw] = 1; putData_val[sw] = d;
    @(negedge clk); putData_en[sw] = 0;
  endtask

  task automatic check_getPSum(input int sw, input logic [15:0] a, b, input string name);
    logic signed [31:0] p;
    logic [15:0] exp;
    p   = $signed(a) * $signed(b);
    exp = {p[31], p[26:12]};
    @(negedge clk);
    while (!getData_rdy[sw]) @(negedge clk);
    if (getData_val[sw] === exp) pass_count++;
    else begin
      fail_count++;
      $display("[FAIL] %s: sw[%0d] got %h, expected %h", name, sw, getData_val[sw], exp);
    end
    getData_en[sw] = 1;
    @(negedge clk); getData_en[sw] = 0;
  endtask

  task automatic load_weights(input bit randomize_weight);
    for (int i = 0; i < NumMultSwitches; i++) begin
      set_cfg(i, MS_INIT_STEADY_VAL, 0);
      weight[i] = randomize_weight ? 16'($urandom) : 16'd4097;
    end
    do_putConfig(NumMultSwitches);
    for (int i = 0; i < NumMultSwitches; i++) do_putData(i, weight[i]);
  endtask

  initial begin
    logic [15:0] x;

    // TEST 1 + 2: every switch computes i+1 partial sums
    reset();
    load_weights(1);
    for (int i = 0; i < NumMultSwitches; i++) set_cfg(i, MS_RUN_LEDGE, i + 1);
    do_putConfig(NumMultSwitches);
    for (int sw = 0; sw < NumMultSwitches; sw++)
      repeat (sw + 1) begin
        x = 16'($urandom);
        do_putData(sw, x);
        check_getPSum(sw, weight[sw], x, "T2_allSw");
      end

    // TEST 3: forward chain, every switch must receive the value from sw[0]
    reset();
    load_weights(1);
    set_cfg(0, MS_RUN_LEDGE, 1);
    for (int i = 1; i < NumMultSwitches; i++) set_cfg(i, MS_RUN_MIDDLE, 1);
    do_putConfig(NumMultSwitches);
    x = 16'($urandom);
    do_putData(0, x);
    for (int sw = 0; sw < NumMultSwitches; sw++)
      check_getPSum(sw, weight[sw], x, "T3_fwd_chain");

    // TEST 4: real backpressure, psum is not read while inputs keep coming
    reset();
    load_weights(1);
    set_cfg(0, MS_RUN_LEDGE, 4);
    do_putConfig(1);
    begin
      logic [15:0] q [4];
      for (int k = 0; k < 4; k++) q[k] = 16'($urandom);
      for (int k = 0; k < 4; k++) do_putData(0, q[k]);
      repeat (13) @(negedge clk);
      for (int k = 0; k < 4; k++) check_getPSum(0, weight[0], q[k], "T4_backpressure");
    end

    $display("PASS : %0d  FAIL : %0d", pass_count, fail_count);
    if (fail_count == 0) $display("*** ALL TESTS PASSED ***");
    $finish;
  end

  initial begin
    #200_000;
    $display("*** TIMEOUT: test did not finish (PASS %0d, FAIL %0d) ***", pass_count, fail_count);
    $finish;
  end
endmodule