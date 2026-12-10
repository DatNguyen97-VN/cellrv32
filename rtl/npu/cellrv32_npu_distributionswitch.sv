`ifndef  _INCL_DEFINITIONS
  `define _INCL_DEFINITIONS
  import cellrv32_npu_package::*;
`endif // _INCL_DEFINITIONS

module cellrv32_npu_distributionswitch (
    input  logic        clk_i            ,
    input  logic        rstn_i           ,
    // data
    input  logic [15:0] newInData_i      ,
    input  logic        newInData_en_i   ,
    output logic [15:0] outDataLeft_o    ,
    output logic        outDataLeft_en_o ,
    output logic [15:0] outDataRight_o   ,
    output logic        outDataRight_en_o,
    // config
    input  DS_Config    newConfig_i      ,
    input  logic        newConfig_en_i
);
    // internal signals
    logic getRoutLeft;
    logic getRoutRight;

    // -------------------------------------------
    // controller
    // -------------------------------------------
    DS_Config stateReg;

    // put new config
    always_ff @( posedge clk_i or negedge rstn_i ) begin : put_new_config
      if (!rstn_i) begin
        stateReg <= DS_IDLE;
      end else if (newConfig_en_i) begin
        stateReg <= newConfig_i; 
      end
    end : put_new_config

    // get route left when state is left or both
    assign getRoutLeft = stateReg[0];

    // get route right when state is right or both
    assign getRoutRight = stateReg[1];

    // -------------------------------------------
    // nic
    // -------------------------------------------
    assign outDataLeft_o     = newInData_i;
    assign outDataLeft_en_o  = newInData_en_i & getRoutLeft;
    assign outDataRight_o    = newInData_i;
    assign outDataRight_en_o = newInData_en_i & getRoutRight;
    
endmodule