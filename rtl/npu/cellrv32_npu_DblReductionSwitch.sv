`ifndef _INCL_DEFINITIONS
  `define _INCL_DEFINITIONS
  import cellrv32_npu_package::*;
`endif // _INCL_DEFINITIONS

module cellrv32_npu_DblReductionSwitch (
  input  logic             clk_i                       ,
  input  logic             rstn_i                      ,
  // putConfig
  input  logic             putConfig_en_i              ,
  input  RN_DblRSConfig    putConfig_val_i             ,
  // putData (0=LL, 1=LR, 2=RL, 3=RR)
  input  logic [3:0]       inputDataPorts_put_en_i     ,
  output logic [3:0]       inputDataPorts_put_ready_o  ,
  input  logic [3:0][15:0] inputDataPorts_put_data_i   ,
  // outputDataPorts (0=L, 1=R)
  input  logic [1:0]       outputDataPorts_get_en_i    ,
  output logic [1:0]       outputDataPorts_get_ready_o ,
  output logic [1:0][15:0] outputDataPorts_get_data_o  ,
  // resultsDataPorts (0=L, 1=R)
  input  logic [1:0]       resultsDataPorts_get_en_i   ,
  output logic [1:0]       resultsDataPorts_get_ready_o,
  output logic [1:0][15:0] resultsDataPorts_get_data_o
);

  // -------------------------------------------------------------------------
  // 1. Controller
  // -------------------------------------------------------------------------
  RN_DBRS_SubMode mode_l, mode_r;
  logic [1:0]     gen_out; // [1]=R, [0]=L

  always_ff @(posedge clk_i or negedge rstn_i) begin
    if (!rstn_i) begin
      mode_l  <= rn_dbrs_submode_idle;
      mode_r  <= rn_dbrs_submode_idle;
      gen_out <= 2'b00;
    end else if (putConfig_en_i) begin
      mode_l  <= putConfig_val_i.mode[3:2];
      mode_r  <= putConfig_val_i.mode[1:0];
      gen_out <= {putConfig_val_i.genOutputR, putConfig_val_i.genOutputL};
    end
  end

  // -------------------------------------------------------------------------
  // 2. Ingress FIFOs (4 lanes) + Datapath Input FIFOs (LL, LR, RL, RR)
  // -------------------------------------------------------------------------
  logic [3:0] ing_not_full, ing_not_empty, ing_deq;
  INT16       ing_data [3:0];

  logic [3:0] dp_not_full, dp_valid, dp_deq;
  INT16       dp_data [3:0];

  for (genvar i = 0; i < 4; i++) begin : gen_input_stages
    assign inputDataPorts_put_ready_o[i] = ing_not_full[i];
    assign ing_deq[i] = ing_not_empty[i] & dp_not_full[i];

    PipelineFifo #(.T(INT16), .DEPTH(2)) u_ing_fifo (
      .clk_i(clk_i), .rstn_i(rstn_i),
      .enq_en_i(inputDataPorts_put_en_i[i] & ing_not_full[i]),
      .notFull_o(ing_not_full[i]),
      .enq_val_i(inputDataPorts_put_data_i[i]),
      .deq_en_i(ing_deq[i]),
      .notEmpty_o(ing_not_empty[i]),
      .first_val_o(ing_data[i])
    );

    PipelineFifo #(.T(INT16), .DEPTH(2)) u_dp_fifo (
      .clk_i(clk_i), .rstn_i(rstn_i),
      .enq_en_i(ing_deq[i]),
      .notFull_o(dp_not_full[i]),
      .enq_val_i(ing_data[i]),
      .deq_en_i(dp_deq[i]),
      .notEmpty_o(dp_valid[i]),
      .first_val_o(dp_data[i])
    );
  end

  // -------------------------------------------------------------------------
  // 3. Adders (0: LL+LR, 1: (LL+LR)+RL, 2: RL+RR, 3: (RL+RR)+LR)
  // -------------------------------------------------------------------------
  INT16 sum_0, sum_1, sum_2, sum_3;

  cellrv32_npu_adder u_add0 (.clk_i(clk_i), .rstn_i(rstn_i), .argA_i(dp_data[0]), .argB_i(dp_data[1]), .resValue_o(sum_0));
  cellrv32_npu_adder u_add1 (.clk_i(clk_i), .rstn_i(rstn_i), .argA_i(sum_0),      .argB_i(dp_data[2]), .resValue_o(sum_1));
  cellrv32_npu_adder u_add2 (.clk_i(clk_i), .rstn_i(rstn_i), .argA_i(dp_data[2]), .argB_i(dp_data[3]), .resValue_o(sum_2));
  cellrv32_npu_adder u_add3 (.clk_i(clk_i), .rstn_i(rstn_i), .argA_i(sum_2),      .argB_i(dp_data[1]), .resValue_o(sum_3));

  // -------------------------------------------------------------------------
  // 4. Reduction Rules, Datapath Output FIFOs & Egress Buffers (L, R)
  // -------------------------------------------------------------------------
  logic [1:0] dp_out_not_full, dp_out_valid, dp_out_enq, dp_out_deq;
  INT16       dp_out_enq_data [1:0];
  INT16       dp_out_data     [1:0];

  logic [1:0] out_buf_not_full, res_buf_not_full;

  // Left rules
  logic r_l3, r_l2, r_l1;
  assign r_l3 = (mode_l == rn_dbrs_submode_addThree) &&
                ((mode_r == rn_dbrs_submode_addOne) || (mode_r == rn_dbrs_submode_idle)) &&
                (&dp_valid[2:0]) && dp_out_not_full[0];
  assign r_l2 = (mode_l == rn_dbrs_submode_addTwo) &&
                (mode_r != rn_dbrs_submode_addThree) &&
                (&dp_valid[1:0]) && dp_out_not_full[0];
  assign r_l1 = (mode_l == rn_dbrs_submode_addOne) &&
                dp_valid[0] && dp_out_not_full[0];

  // Right rules
  logic r_r3, r_r2, r_r1;
  assign r_r3 = (mode_r == rn_dbrs_submode_addThree) &&
                (mode_l != rn_dbrs_submode_addThree) && (mode_l != rn_dbrs_submode_addTwo) &&
                dp_valid[3] && dp_valid[2] && dp_valid[1] && dp_out_not_full[1];
  assign r_r2 = (mode_r == rn_dbrs_submode_addTwo) &&
                (mode_l != rn_dbrs_submode_addThree) &&
                (&dp_valid[3:2]) && dp_out_not_full[1];
  assign r_r1 = (mode_r == rn_dbrs_submode_addOne) &&
                dp_valid[3] && dp_out_not_full[1];

  assign dp_deq[0] = r_l3 | r_l2 | r_l1;
  assign dp_deq[1] = r_l3 | r_l2 | r_r3;
  assign dp_deq[2] = r_l3 | r_r3 | r_r2;
  assign dp_deq[3] = r_r3 | r_r2 | r_r1;

  always_comb begin
    dp_out_enq[0]      = r_l3 | r_l2 | r_l1;
    dp_out_enq_data[0] = r_l3 ? sum_1 : (r_l2 ? sum_0 : dp_data[0]);

    dp_out_enq[1]      = r_r3 | r_r2 | r_r1;
    dp_out_enq_data[1] = r_r3 ? sum_3 : (r_r2 ? sum_2 : dp_data[3]);
  end

  for (genvar s = 0; s < 2; s++) begin : gen_lanes
    assign dp_out_deq[s] = dp_out_valid[s] & (gen_out[s] ? res_buf_not_full[s] : out_buf_not_full[s]);

    PipelineFifo #(.T(INT16), .DEPTH(2)) u_dp_out_fifo (
      .clk_i(clk_i), .rstn_i(rstn_i),
      .enq_en_i(dp_out_enq[s]), .notFull_o(dp_out_not_full[s]), .enq_val_i(dp_out_enq_data[s]),
      .deq_en_i(dp_out_deq[s]), .notEmpty_o(dp_out_valid[s]),   .first_val_o(dp_out_data[s])
    );

    PipelineFifo #(.T(INT16), .DEPTH(2)) u_out_buf (
      .clk_i(clk_i), .rstn_i(rstn_i),
      .enq_en_i(dp_out_deq[s] & ~gen_out[s]), .notFull_o(out_buf_not_full[s]), .enq_val_i(dp_out_data[s]),
      .deq_en_i(outputDataPorts_get_ready_o[s] & outputDataPorts_get_en_i[s]),
      .notEmpty_o(outputDataPorts_get_ready_o[s]), .first_val_o(outputDataPorts_get_data_o[s])
    );

    PipelineFifo #(.T(INT16), .DEPTH(2)) u_res_buf (
      .clk_i(clk_i), .rstn_i(rstn_i),
      .enq_en_i(dp_out_deq[s] & gen_out[s]), .notFull_o(res_buf_not_full[s]), .enq_val_i(dp_out_data[s]),
      .deq_en_i(resultsDataPorts_get_ready_o[s] & resultsDataPorts_get_en_i[s]),
      .notEmpty_o(resultsDataPorts_get_ready_o[s]), .first_val_o(resultsDataPorts_get_data_o[s])
    );
  end

endmodule