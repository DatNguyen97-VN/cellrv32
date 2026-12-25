`ifndef _INCL_DEFINITIONS
  `define _INCL_DEFINITIONS
  import cellrv32_npu_package::*;
`endif // _INCL_DEFINITIONS

module cellrv32_npu_SglReductionSwitch (
  input  logic             clk_i                       ,
  input  logic             rstn_i                      ,
  // controlPorts
  input  logic             putConfig_en_i              ,
  input  RN_SglRSConfig    putConfig_val_i             ,
  // inputDataPorts[0:1]
  input  logic [1:0]       inputDataPorts_put_en_i     ,
  output logic [1:0]       inputDataPorts_put_ready_o  ,
  input  logic [1:0][15:0] inputDataPorts_put_data_i   ,
  // outputDataPorts
  input  logic             outputDataPorts_get_en_i    ,
  output logic             outputDataPorts_get_ready_o ,
  output INT16             outputDataPorts_get_data_o  ,
  // resultsDataPorts
  input  logic             resultsDataPorts_get_en_i   ,
  output logic             resultsDataPorts_get_ready_o,
  output INT16             resultsDataPorts_get_data_o
);

  // -------------------------------------------------------------------------
  // 1. Controller
  // -------------------------------------------------------------------------
  RN_SGRS_Mode mode;
  logic        gen_output;

  always_ff @(posedge clk_i or negedge rstn_i) begin
    if (!rstn_i) begin
      mode       <= rn_sgrs_mode_idle;
      gen_output <= 1'b0;
    end else if (putConfig_en_i) begin
      mode       <= putConfig_val_i.mode;
      gen_output <= putConfig_val_i.genOutput;
    end
  end

  // -------------------------------------------------------------------------
  // 2. Ingress FIFO (2 lanes)
  // -------------------------------------------------------------------------
  logic [1:0] ing_not_full, ing_not_empty, ing_enq, ing_deq;
  INT16       ing_data [1:0];

  for (genvar i = 0; i < 2; i++) begin : gen_ingress
    assign inputDataPorts_put_ready_o[i] = ing_not_full[i];
    assign ing_enq[i]                    = inputDataPorts_put_en_i[i] & ing_not_full[i];

    PipelineFifo #(.T(INT16), .DEPTH(2)) u_ing_fifo (
      .clk_i(clk_i), .rstn_i(rstn_i),
      .enq_en_i(ing_enq[i]), .notFull_o(ing_not_full[i]), .enq_val_i(inputDataPorts_put_data_i[i]),
      .deq_en_i(ing_deq[i]), .notEmpty_o(ing_not_empty[i]), .first_val_o(ing_data[i])
    );
  end

  // -------------------------------------------------------------------------
  // 3. Datapath FIFOs + Adder
  // -------------------------------------------------------------------------
  logic dpL_not_full, dpL_valid, dpL_deq;
  logic dpR_not_full, dpR_valid, dpR_deq;
  logic dpO_not_full, dpO_valid, dpO_enq, dpO_deq;
  INT16 dpL_data, dpR_data, dpO_data, dpO_enq_data, adder_res;

  assign ing_deq[0] = ing_not_empty[0] & dpL_not_full;
  assign ing_deq[1] = ing_not_empty[1] & dpR_not_full;

  PipelineFifo #(.T(INT16), .DEPTH(2)) u_dp_fifoL (
    .clk_i(clk_i), .rstn_i(rstn_i),
    .enq_en_i(ing_deq[0]), .notFull_o(dpL_not_full), .enq_val_i(ing_data[0]),
    .deq_en_i(dpL_deq),   .notEmpty_o(dpL_valid),   .first_val_o(dpL_data)
  );

  PipelineFifo #(.T(INT16), .DEPTH(2)) u_dp_fifoR (
    .clk_i(clk_i), .rstn_i(rstn_i),
    .enq_en_i(ing_deq[1]), .notFull_o(dpR_not_full), .enq_val_i(ing_data[1]),
    .deq_en_i(dpR_deq),   .notEmpty_o(dpR_valid),   .first_val_o(dpR_data)
  );

  cellrv32_npu_adder #(.WIDTH($bits(INT16))) u_adder (
    .clk_i(clk_i), .rstn_i(rstn_i),
    .argA_i(dpL_data), .argB_i(dpR_data), .resValue_o(adder_res)
  );

  logic rule_add, rule_left, rule_right;
  assign rule_add   = (mode == rn_sgrs_mode_addTwo)    & dpL_valid & dpR_valid & dpO_not_full;
  assign rule_left  = (mode == rn_sgrs_mode_flowLeft)  & dpL_valid               & dpO_not_full;
  assign rule_right = (mode == rn_sgrs_mode_flowRight) & dpR_valid               & dpO_not_full;

  assign dpL_deq = rule_add | rule_left;
  assign dpR_deq = rule_add | rule_right;

  always_comb begin
    dpO_enq      = rule_add | rule_left | rule_right;
    dpO_enq_data = '0;
    case (mode)
      rn_sgrs_mode_addTwo:    dpO_enq_data = adder_res;
      rn_sgrs_mode_flowLeft:  dpO_enq_data = dpL_data;
      rn_sgrs_mode_flowRight: dpO_enq_data = dpR_data;
      default:                dpO_enq      = 1'b0;
    endcase
  end

  PipelineFifo #(.T(INT16), .DEPTH(2)) u_dp_fifoOut (
    .clk_i(clk_i), .rstn_i(rstn_i),
    .enq_en_i(dpO_enq),  .notFull_o(dpO_not_full), .enq_val_i(dpO_enq_data),
    .deq_en_i(dpO_deq),  .notEmpty_o(dpO_valid),   .first_val_o(dpO_data)
  );

  // -------------------------------------------------------------------------
  // 4. Egress Buffers (output vs result)
  // -------------------------------------------------------------------------
  logic out_not_full, res_not_full;
  logic out_enq, res_enq;

  assign dpO_deq = dpO_valid & (gen_output ? res_not_full : out_not_full);
  assign out_enq = dpO_deq & ~gen_output;
  assign res_enq = dpO_deq &  gen_output;

  PipelineFifo #(.T(INT16), .DEPTH(2)) u_out_buf (
    .clk_i(clk_i), .rstn_i(rstn_i),
    .enq_en_i(out_enq), .notFull_o(out_not_full), .enq_val_i(dpO_data),
    .deq_en_i(outputDataPorts_get_ready_o & outputDataPorts_get_en_i),
    .notEmpty_o(outputDataPorts_get_ready_o), .first_val_o(outputDataPorts_get_data_o)
  );

  PipelineFifo #(.T(INT16), .DEPTH(2)) u_res_buf (
    .clk_i(clk_i), .rstn_i(rstn_i),
    .enq_en_i(res_enq), .notFull_o(res_not_full), .enq_val_i(dpO_data),
    .deq_en_i(resultsDataPorts_get_ready_o & resultsDataPorts_get_en_i),
    .notEmpty_o(resultsDataPorts_get_ready_o), .first_val_o(resultsDataPorts_get_data_o)
  );

endmodule