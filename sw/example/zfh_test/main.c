// ################################################################################################
// # << CELLRV32 - RISC-V Half-Precision Floating-Point 'Zfh' Extension Verification Program >>   #
// ################################################################################################


/**********************************************************************//**
 * @file zfh_test/main.c
 * @author Dat Nguyen
 * @brief Verification program for the CELLRV32 'Zfh' extension using pseudo-random data as input; compares results from hardware against pure-sw reference functions.
 **************************************************************************/

#include <cellrv32.h>
#include <float.h>
#include <math.h>
#include "cellrv32_zfh_extension_intrinsics.h"

#ifdef NAN
/* NAN is supported */
#else
#warning NAN macro not supported!
#endif
#ifdef INFINITY
/* INFINITY is supported */
#else
#warning INFINITY macro not supported!
#endif


/**********************************************************************//**
 * @name User configuration
 **************************************************************************/
/**@{*/
/** UART BAUD rate */
#define BAUD_RATE          (19200)
//** Number of test cases for each instruction */
#define NUM_TEST_CASES     (10)
//** Silent mode (only show actual errors when != 0) */
#define SILENT_MODE        (1)
//** Run load/store tests when != 0 */
#define RUN_LOADTORE_TESTS (1)
//** Run move tests when != 0 */
#define RUN_MOVE_TESTS     (1)
//** Run conversion tests when != 0 */
#define RUN_CONV_TESTS     (1)
//** Run add/sub tests when != 0 */
#define RUN_ADDSUB_TESTS   (1)
//** Run multiplication tests when != 0 */
#define RUN_MUL_TESTS      (1)
//** Run division tests when != 0 */
#define RUN_DIV_TESTS      (1)
//** Run square root tests when != 0 */
#define RUN_SQRT_TESTS     (1)
//** Run min/max tests when != 0 */
#define RUN_MINMAX_TESTS   (1)
//** Run comparison tests when != 0 */
#define RUN_COMPARE_TESTS  (1)
//** Run sign-injection tests when != 0 */
#define RUN_SGNINJ_TESTS   (1)
//** Run classify tests when != 0 */
#define RUN_CLASSIFY_TESTS (1)
//** Run fused-multiply add/sub tests when != 0 */
#define RUN_FUSED_TESTS    (1)


// Prototypes
uint16_t get_test_vector16(void);
uint32_t get_test_vector32(void);
uint32_t xorshift32(void);
uint32_t verify_result(uint32_t num, uint32_t opa, uint32_t opb, uint32_t ref, uint32_t res);
uint32_t verify_result3(uint32_t num, uint16_t opa, uint16_t opb, uint16_t opc, uint16_t ref, uint16_t res);
void print_report(uint32_t num_err);


/**********************************************************************//**
 * Main function; test all available operations of the CELLRV32 'Zfh' extensions using bit floating-point hardware intrinsics and software-only reference functions (emulation).
 *
 * @note This program requires the Zfh CPU extension.
 *
 * @return 0 if execution was successful
 **************************************************************************/
 int main() {

  uint32_t err_cnt = 0;
  uint32_t err_cnt_total = 0;
  uint32_t test_cnt = 0;
  uint32_t i = 0;
  float16_conv_t vector_a;
  float16_conv_t vector_b;
  float16_conv_t vector_c;
  float16_conv_t vector_d;
  float16_conv_t vector_e;
  float16_conv_t vector_f;
  
  float_conv_t opa;
  float_conv_t opb;
  
  float_conv_t res_hw;
  float_conv_t res_sw;

   // initialize CELLRV32 run-time environment
  cellrv32_rte_setup();

  // setup UART at default baud rate, no interrupts
  cellrv32_uart0_setup(BAUD_RATE, 0);

  // print project logo via UART
  cellrv32_rte_print_logo();

  // check available hardware extensions and compare with compiler flags
  cellrv32_rte_check_isa(0); // silent = 0 -> show message if isa mismatch


  // Disable compilation by default
#ifndef RUN_CHECK
  #warning Program HAS NOT BEEN COMPILED! Use >>make USER_FLAGS+=-DRUN_CHECK clean_all exe<< to compile it.

  // inform the user if you are actually executing this
  cellrv32_uart0_printf("ERROR! Program has not been compiled. Use >>make USER_FLAGS+=-DRUN_CHECK clean_all exe<< to compile it.\n");

  return 1;
#endif


  // intro
  cellrv32_uart0_printf("<<< Zfh extension test >>>\n");

  // check if Zfh extension is implemented at all
  if ((cellrv32_cpu_csr_read(CSR_MXISA) & (1<<CSR_MXISA_ZFH)) == 0) {
    cellrv32_uart0_puts("Error! <Zfh> extension not synthesized!\n");
    return 1;
  } else {
    cellrv32_uart0_puts("Info: <Zfh> extension synthesized.\n");
  }

  //
  // check if GPIO device is implemented at all
  if (cellrv32_gpio_available()) {
    cellrv32_uart0_puts("Info: <GPIO> device synthesized.\n\n");
  } else {
    cellrv32_uart0_puts("Error! <GPIO> device not synthesized!\n\n");
    return 1;
  }

#if (SILENT_MODE != 0)
  cellrv32_uart0_printf("SILENT_MODE enabled (only showing actual errors)\n");
#endif
  cellrv32_uart0_printf("Test cases per instruction: %u\n", (uint32_t)NUM_TEST_CASES);
  cellrv32_uart0_printf("> **Note:** Intended only for early hardware bring-up of the Zfh extension design, not for full verification or sign-off.\n");
  

  // clear exception status word
  cellrv32_cpu_csr_write(CSR_FFLAGS, 0); // real hardware
  feclearexcept(FE_ALL_EXCEPT); // software runtime (GCC floating-point emulation)
  // clear all gpio pins
  cellrv32_gpio_port_set(0);

  
// ----------------------------------------------------------------------------
// Load/Store Tests
// ----------------------------------------------------------------------------

#if (RUN_LOADTORE_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FLH (load) and FSH (store)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    int32_t offset = 0;
    res_hw.binary_value = riscv_intrinsic_flh((uint32_t)&vector_a.binary_value, offset);
    riscv_intrinsic_fsh((uint32_t)&vector_b.binary_value, res_hw.binary_value, offset);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, vector_a.binary_value, vector_b.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Move Tests
// ----------------------------------------------------------------------------

#if (RUN_MOVE_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FMV.X.H (move half to int) and FMV.H.X (move int to half)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    res_hw.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_b.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, vector_a.binary_value, vector_b.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Conversion Tests
// ----------------------------------------------------------------------------

#if (RUN_CONV_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FCVT.H.WU (unsigned integer to half)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    // hardware
    res_hw.binary_value = riscv_intrinsic_fcvt_hwu(vector_a.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = riscv_emulate_fcvt_hwu(vector_a.binary_value);
    res_sw.binary_value = float2half(opa.float_value);
    // verification
    err_cnt += verify_result(i, vector_a.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FCVT.H.W (signed integer to half)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    // hardware
    res_hw.binary_value = riscv_intrinsic_fcvt_hw((int32_t)vector_a.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = riscv_emulate_fcvt_hw((int32_t)vector_a.binary_value);
    res_sw.binary_value = float2half(opa.float_value);
    // verification
    err_cnt += verify_result(i, vector_a.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FCVT.WU.H (half to unsigned integer)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    // hardware
    res_hw.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    res_hw.binary_value = riscv_intrinsic_fcvt_wuh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    res_sw.binary_value = riscv_emulate_fcvt_wuh(opa.float_value);
    // verification
    err_cnt += verify_result(i, vector_a.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FCVT.W.H (half to signed integer)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    // hardware
    res_hw.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    res_hw.binary_value = riscv_intrinsic_fcvt_wh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    res_sw.binary_value = riscv_emulate_fcvt_wh(opa.float_value);
    // verification
    err_cnt += verify_result(i, vector_a.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Add/Sub Tests
// ----------------------------------------------------------------------------

#if (RUN_ADDSUB_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FADD.H (addtion)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_faddh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.float_value = riscv_emulate_faddh(opa.float_value, opb.float_value);
    res_sw.binary_value = float2half(res_sw.float_value);
     // verification
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FSUB.H (subtraction)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fsubh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.float_value = riscv_emulate_fsubh(opa.float_value, opb.float_value);
    res_sw.binary_value = float2half(res_sw.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Multiplication Tests
// ----------------------------------------------------------------------------

#if (RUN_MUL_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FMUL.H (multiplication)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmulh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.float_value = riscv_emulate_fmulh(opa.float_value, opb.float_value);
    res_sw.binary_value = float2half(res_sw.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Division Tests
// ----------------------------------------------------------------------------

#if (RUN_DIV_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FDIV.H (division)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
   // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fdivh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.float_value = riscv_emulate_fdivh(opa.float_value, opb.float_value);
    res_sw.binary_value = float2half(res_sw.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Square Root Tests
// ----------------------------------------------------------------------------

#if (RUN_SQRT_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FSQRT.H (square root)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    res_hw.binary_value = riscv_intrinsic_fsqrth(vector_c.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    res_sw.float_value = riscv_emulate_fsqrth(opa.float_value);
    res_sw.binary_value = float2half(res_sw.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Min/Max Tests
// ----------------------------------------------------------------------------

#if (RUN_MINMAX_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FMIN.H (select minimum)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fminh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.float_value = riscv_emulate_fminh(opa.float_value, opb.float_value);
    res_sw.binary_value = float2half(res_sw.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FMAX.H (select maximum)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmaxh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.float_value = riscv_emulate_fmaxh(opa.float_value, opb.float_value);
    res_sw.binary_value = float2half(res_sw.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Comparison Tests
// ----------------------------------------------------------------------------

#if (RUN_COMPARE_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FEQ.H (compare if equal)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_feqh(vector_c.binary_value, vector_d.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.binary_value = riscv_emulate_feqh(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FLT.H (compare if less-than)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_flth(vector_c.binary_value, vector_d.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.binary_value = riscv_emulate_flth(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FLE.H (compare if less-than-or-equal)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fleh(vector_c.binary_value, vector_d.binary_value);
    // software emulation
    opa.float_value = half2float(vector_a.binary_value);
    opb.float_value = half2float(vector_b.binary_value);
    res_sw.binary_value = riscv_emulate_fleh(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Sign-Injection Tests
// ----------------------------------------------------------------------------

#if (RUN_SGNINJ_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FSGNJ.H (sign-injection)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fsgnjh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    res_sw.binary_value = riscv_emulate_fsgnjh(vector_a.binary_value, vector_b.binary_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FSGNJN.H (sign-injection NOT)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fsgnjnh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    res_sw.binary_value = riscv_emulate_fsgnjnh(vector_a.binary_value, vector_b.binary_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FSGNJX.H (sign-injection XOR)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    vector_b.binary_value = get_test_vector16();
    // hardware
    vector_c.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    res_hw.binary_value = riscv_intrinsic_fsgnjxh(vector_c.binary_value, vector_d.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    res_sw.binary_value = riscv_emulate_fsgnjxh(vector_a.binary_value, vector_b.binary_value);
    err_cnt += verify_result(i, vector_a.binary_value, vector_b.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Classify Tests
// ----------------------------------------------------------------------------

#if (RUN_CLASSIFY_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FCLASS.H (classify)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    // generate vector
    vector_a.binary_value = get_test_vector16();
    // hardware
    vector_b.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    res_hw.binary_value = riscv_intrinsic_fclassh(vector_b.binary_value);
    // software emulation
    res_sw.binary_value = riscv_emulate_fclassh(vector_a.binary_value);
    err_cnt += verify_result(i, vector_a.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Fused-Multiplication Tests
// ----------------------------------------------------------------------------

#if (RUN_FUSED_TESTS != 0)
// ----------------------------------------------------------------------------
// Fused-Multiply Add/Sub Tests
// ----------------------------------------------------------------------------
  cellrv32_uart0_printf("\n#%u: FMADD.H (fused-multiply addition)...\n", test_cnt);
  err_cnt = 0;
  // operands: a*b (+/-) c   (half precision, rm = RNE)
  const uint16_t fma_a[100] = {
    0x3c01, 0x4000, 0x3e00, 0x2e66, 0x7bff, 0x3c01, 0xd7b7, 0x3800, 0x6c01, 0x7c00,
    0x0001, 0x0200, 0x0400, 0x03ff, 0x0001, 0x0003, 0x0200, 0x7bff, 0x3c00, 0x7e00,
    0x0000, 0x8000, 0x0001, 0x8001, 0x03ff, 0x83ff, 0x0400, 0x8400, 0x3c00, 0xbc00,
    0x7bff, 0xfbff, 0x7c00, 0xfc00, 0x7e00, 0xfe00, 0x3c00, 0x4000, 0xc000, 0x3800,
    0xb800, 0x0400, 0x8400, 0x0001, 0x8001, 0x7bff, 0xfbff, 0x3c00, 0xbc00, 0x4000,
    0xc000, 0x0000, 0x8000, 0x7c00, 0xfc00, 0x7e00, 0x03ff, 0x83ff, 0x0400, 0x3800,
    0x4a21, 0xbc84, 0x19a3, 0x9f10, 0x56c2, 0xc345, 0x2b78, 0x7e00, 0x0812, 0x8d44,
    0x3f91, 0x6104, 0xa7b9, 0x1120, 0x4e55, 0xc901, 0x0533, 0x7e00, 0x51a0, 0xb412,
    0x23e7, 0x6888, 0x92a4, 0x3d19, 0x7a01, 0x881f, 0x4432, 0xcf10, 0x1e66, 0x5d80,
    0xa044, 0x36b2, 0x6f11, 0x8e90, 0x29c3, 0x5308, 0xb7a1, 0x0c45, 0x4b09, 0x7e00
  };
  
  const uint16_t fma_b[100] = {
    0x3e00, 0x4200, 0xc400, 0x4900, 0x4000, 0x3c01, 0x3e75, 0x3800, 0x3c01, 0x0000,
    0x3c00, 0x4000, 0x3800, 0x3c00, 0x3800, 0x4200, 0x0200, 0x7bff, 0x3c00, 0x3c00,
    0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x3c00,
    0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x3c00, 0x4000, 0xc000, 0x3800, 0x0400,
    0x0001, 0x7bff, 0xbc00, 0x03ff, 0x8400, 0x3c00, 0x4000, 0xfbff, 0x7c00, 0x0000,
    0x8000, 0x4200, 0xc200, 0x3c00, 0x3c00, 0x3c00, 0x4000, 0x3800, 0xbc00, 0x0001,
    0x3c12, 0x4501, 0xb8a4, 0x2c11, 0x3d40, 0x6219, 0x8a43, 0x4100, 0x54a8, 0x1c77,
    0x7e00, 0x9b21, 0x3a90, 0x6642, 0xbc18, 0x0f33, 0x4d21, 0xc408, 0x27c0, 0x7e00,
    0x5912, 0xa334, 0x1788, 0x6c55, 0x3e02, 0xb9f0, 0x0b14, 0x48a2, 0x7e00, 0x91c3,
    0x2e41, 0x5f20, 0xc712, 0x1904, 0x63a9, 0x8c55, 0x3b88, 0x7e00, 0x5611, 0xa8d0
  };
  
  const uint16_t fma_c[100] = {
    0x1400, 0x3c00, 0x3800, 0xbc00, 0xfbff, 0xbc00, 0x4e40, 0x3400, 0xec00, 0x3c00,
    0x0003, 0x0000, 0x0000, 0x0001, 0x0000, 0x0400, 0x0001, 0x3c00, 0x8000, 0x3c00,
    0x0000, 0x8000, 0x0000, 0x0001, 0x0400, 0x3c00, 0xbc00, 0x7bff, 0x0000, 0x8000,
    0x3c00, 0xbc00, 0x0000, 0x8000, 0x7e00, 0x3c00, 0x3800, 0x0400, 0xbc00, 0x0001,
    0x03ff, 0x8000, 0x3c00, 0xfbff, 0x0200, 0xbc00, 0x7c00, 0x0000, 0x4000, 0x3c00,
    0x0000, 0x8000, 0x3c00, 0xbc00, 0x7e00, 0x0001, 0x0000, 0x4200, 0x8000, 0x0400,
    0xbc10, 0x3f22, 0x8e04, 0x4a19, 0xc308, 0x1744, 0x5c91, 0xa218, 0x3e77, 0x7e00,
    0x4902, 0xc814, 0x23a0, 0x9b44, 0x5119, 0xbc88, 0x0f01, 0x6732, 0x8d11, 0x3c90,
    0x7e00, 0x4b44, 0xb612, 0x1c88, 0x6430, 0x9a01, 0x3e14, 0x7e00, 0x4c22, 0xa908,
    0x2519, 0x5e40, 0x8c11, 0x3d88, 0x7e00, 0x4704, 0xb122, 0x14a0, 0x6918, 0x8f44
  };

  // expected results
  const uint16_t fmadd_exp[100] = {
    0x3e02, 0x4700, 0xc580, 0x8c00, 0x7bff, 0x1800, 0xd972, 0x3800, 0x4800, 0x7e00,
    0x0004, 0x0400, 0x0200, 0x0400, 0x0000, 0x0409, 0x0001, 0x7c00, 0x3c00, 0x7e00,
    0x0000, 0x8000, 0x0001, 0x0000, 0x07ff, 0x3c00, 0xbc00, 0x7bff, 0x3c00, 0xbc00,
    0x7bff, 0xfbff, 0x7c00, 0xfc00, 0x7e00, 0x7e00, 0x4100, 0xc400, 0xc000, 0x0201,
    0x03fe, 0x43ff, 0x3c00, 0xfbff, 0x0200, 0x7bff, 0x7c00, 0xfbff, 0xfc00, 0x3c00,
    0x0000, 0x0000, 0x3c00, 0x7c00, 0x7e00, 0x7e00, 0x07fe, 0x4200, 0x8400, 0x0400,
    0x49bb, 0xc3bb, 0x9806, 0x4a19, 0x5853, 0xe98a, 0x5c91, 0x7e00, 0x3e80, 0x7e00,
    0x7e00, 0xc932, 0xa10c, 0x3bfd, 0x4b6e, 0xbc8d, 0x1835, 0x7e00, 0x3d73, 0x7e00,
    0x7e00, 0xcc87, 0xb612, 0x6d85, 0x7c00, 0x99d0, 0x3e15, 0x7e00, 0x7e00, 0xb497,
    0x24e4, 0x609e, 0xfa3f, 0x3d88, 0x7e00, 0x4700, 0xb8e0, 0x7e00, 0x6bc3, 0x7e00,
  };
  
  const uint16_t fmsub_exp[100] = {
    0x3e00, 0x4500, 0xc680, 0x4000, 0x7c00, 0x4001, 0xdb02, 0x0000, 0x7001, 0x7e00,
    0x8002, 0x0400, 0x0200, 0x03fe, 0x0000, 0x83f7, 0x8001, 0x7c00, 0x3c00, 0x7e00,
    0x0000, 0x0000, 0x0001, 0x8002, 0x8001, 0xbc00, 0x3c00, 0xfbff, 0x3c00, 0xbc00,
    0x7bff, 0xfbff, 0x7c00, 0xfc00, 0x7e00, 0x7e00, 0x3e00, 0xc400, 0x0000, 0x01ff,
    0x8400, 0x43ff, 0xbc00, 0x7bff, 0x8200, 0x7bff, 0xfc00, 0xfbff, 0xfc00, 0xbc00,
    0x0000, 0x0000, 0xbc00, 0x7c00, 0x7e00, 0x7e00, 0x07fe, 0xc200, 0x8400, 0x8400,
    0x4abf, 0xc76f, 0x9509, 0xca19, 0x588b, 0xe98a, 0xdc91, 0x7e00, 0xbe6e, 0x7e00,
    0x7e00, 0x45ec, 0xa913, 0x3c06, 0xd42b, 0x3c83, 0x14ea, 0x7e00, 0x3d73, 0x7e00,
    0x7e00, 0xd1e5, 0x3612, 0x6d85, 0x7c00, 0x1a32, 0xbe13, 0x7e00, 0x7e00, 0xb2aa,
    0xa54e, 0xda89, 0xfa3f, 0xbd88, 0x7e00, 0xc708, 0xb49e, 0x7e00, 0xe4da, 0x7e00,
  };
  
  const uint16_t fnmadd_exp[100] = {
    0xbe02, 0xc700, 0x4580, 0x0c00, 0xfbff, 0x9800, 0x5972, 0xb800, 0xc800, 0x7e00,
    0x8004, 0x8400, 0x8200, 0x8400, 0x8000, 0x8409, 0x8001, 0xfc00, 0xbc00, 0x7e00,
    0x8000, 0x0000, 0x8001, 0x0000, 0x87ff, 0xbc00, 0x3c00, 0xfbff, 0xbc00, 0x3c00,
    0xfbff, 0x7bff, 0xfc00, 0x7c00, 0x7e00, 0x7e00, 0xc100, 0x4400, 0x4000, 0x8201,
    0x83fe, 0xc3ff, 0xbc00, 0x7bff, 0x8200, 0xfbff, 0xfc00, 0x7bff, 0x7c00, 0xbc00,
    0x8000, 0x0000, 0xbc00, 0xfc00, 0x7e00, 0x7e00, 0x87fe, 0xc200, 0x0400, 0x8400,
    0xc9bb, 0x43bb, 0x1806, 0xca19, 0xd853, 0x698a, 0xdc91, 0x7e00, 0xbe80, 0x7e00,
    0x7e00, 0x4932, 0x210c, 0xbbfd, 0xcb6e, 0x3c8d, 0x9835, 0x7e00, 0xbd73, 0x7e00,
    0x7e00, 0x4c87, 0x3612, 0xed85, 0xfc00, 0x19d0, 0xbe15, 0x7e00, 0x7e00, 0x3497,
    0xa4e4, 0xe09e, 0x7a3f, 0xbd88, 0x7e00, 0xc700, 0x38e0, 0x7e00, 0xebc3, 0x7e00,
  };
  
  const uint16_t fnmsub_exp[100] = {
    0xbe00, 0xc500, 0x4680, 0xc000, 0xfc00, 0xc001, 0x5b02, 0x0000, 0xf001, 0x7e00,
    0x0002, 0x8400, 0x8200, 0x83fe, 0x8000, 0x03f7, 0x0001, 0xfc00, 0xbc00, 0x7e00,
    0x0000, 0x0000, 0x8001, 0x0002, 0x0001, 0x3c00, 0xbc00, 0x7bff, 0xbc00, 0x3c00,
    0xfbff, 0x7bff, 0xfc00, 0x7c00, 0x7e00, 0x7e00, 0xbe00, 0x4400, 0x0000, 0x81ff,
    0x0400, 0xc3ff, 0x3c00, 0xfbff, 0x0200, 0xfbff, 0x7c00, 0x7bff, 0x7c00, 0x3c00,
    0x0000, 0x8000, 0x3c00, 0xfc00, 0x7e00, 0x7e00, 0x87fe, 0x4200, 0x0400, 0x0400,
    0xcabf, 0x476f, 0x1509, 0x4a19, 0xd88b, 0x698a, 0x5c91, 0x7e00, 0x3e6e, 0x7e00,
    0x7e00, 0xc5ec, 0x2913, 0xbc06, 0x542b, 0xbc83, 0x94ea, 0x7e00, 0xbd73, 0x7e00,
    0x7e00, 0x51e5, 0xb612, 0xed85, 0xfc00, 0x9a32, 0x3e13, 0x7e00, 0x7e00, 0x32aa,
    0x254e, 0x5a89, 0x7a3f, 0x3d88, 0x7e00, 0x4708, 0x349e, 0x7e00, 0x64da, 0x7e00,
  };

  for (i=0;i<(uint32_t)sizeof(fma_a)/sizeof(fma_a[0]); i++) {
    // generate vector
    vector_a.binary_value = fma_a[i];
    vector_b.binary_value = fma_b[i];
    vector_c.binary_value = fma_c[i];
    // hardware
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_e.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    vector_f.binary_value = riscv_intrinsic_fmv_hx(vector_c.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmaddh(vector_d.binary_value, vector_e.binary_value, vector_f.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    res_sw.binary_value = fmadd_exp[i];
     // verification
    err_cnt += verify_result3(i, vector_a.binary_value, vector_b.binary_value, vector_c.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FMSUB.H (fused-multiply subtraction)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)sizeof(fma_a)/sizeof(fma_a[0]); i++) {
    // generate vector
    vector_a.binary_value = fma_a[i];
    vector_b.binary_value = fma_b[i];
    vector_c.binary_value = fma_c[i];
    // hardware
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_e.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    vector_f.binary_value = riscv_intrinsic_fmv_hx(vector_c.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmsubh(vector_d.binary_value, vector_e.binary_value, vector_f.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    res_sw.binary_value = fmsub_exp[i];
    // verification
    err_cnt += verify_result3(i, vector_a.binary_value, vector_b.binary_value, vector_c.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;


// ----------------------------------------------------------------------------
// Fused-Negated-Multiply Add/Sub Tests
// ----------------------------------------------------------------------------
  cellrv32_uart0_printf("\n#%u: FNMADD.H (fused-negated-multiply addition)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)sizeof(fma_a)/sizeof(fma_a[0]); i++) {
    // generate vector
    vector_a.binary_value = fma_a[i];
    vector_b.binary_value = fma_b[i];
    vector_c.binary_value = fma_c[i];
    // hardware
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_e.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    vector_f.binary_value = riscv_intrinsic_fmv_hx(vector_c.binary_value);
    res_hw.binary_value = riscv_intrinsic_fnmaddh(vector_d.binary_value, vector_e.binary_value, vector_f.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    res_sw.binary_value = fnmadd_exp[i];
     // verification
    err_cnt += verify_result3(i, vector_a.binary_value, vector_b.binary_value, vector_c.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FNMSUB.H (fused-negated-multiply subtraction)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)sizeof(fma_a)/sizeof(fma_a[0]); i++) {
    // generate vector
    vector_a.binary_value = fma_a[i];
    vector_b.binary_value = fma_b[i];
    vector_c.binary_value = fma_c[i];
    // hardware
    vector_d.binary_value = riscv_intrinsic_fmv_hx(vector_a.binary_value);
    vector_e.binary_value = riscv_intrinsic_fmv_hx(vector_b.binary_value);
    vector_f.binary_value = riscv_intrinsic_fmv_hx(vector_c.binary_value);
    res_hw.binary_value = riscv_intrinsic_fnmsubh(vector_d.binary_value, vector_e.binary_value, vector_f.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xh(res_hw.binary_value);
    // software emulation
    res_sw.binary_value = fnmsub_exp[i];
    err_cnt += verify_result3(i, vector_a.binary_value, vector_b.binary_value, vector_c.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Final report
// ----------------------------------------------------------------------------

  if (err_cnt_total != 0) {
    cellrv32_uart0_printf("\n%c[1m[ZFH EXTENSION VERIFICATION FAILED!]%c[0m\n", 27, 27);
    cellrv32_uart0_printf("%u errors in %u test cases\n", err_cnt_total, test_cnt*(uint32_t)NUM_TEST_CASES);
    // ----------------------------------------------------------------------------
    // ShutDown Generator
    // ----------------------------------------------------------------------------
    cellrv32_gpio_port_set(0xFFFFFFFFFFFFFFFF);
    return 1;
  }
  else {
    cellrv32_uart0_printf("\n%c[1m[ZFH EXTENSION VERIFICATION SUCCESSFUL...]%c[0m\n", 27, 27);
    // ----------------------------------------------------------------------------
    // ShutDown Generator
    // ----------------------------------------------------------------------------
    cellrv32_gpio_port_set(0xFFFFFFFFFFFFFFFF);
    return 0;
  }

 }


/**********************************************************************//**
 * Generate 16-bit test data (including special values like INFINITY every now and then).
 *
 * @return Test data (16-bit).
 **************************************************************************/
uint16_t get_test_vector16(void) {

  float_conv_t tmp;

  // generate special value "every" ~256th time this function is called
  if ((xorshift32() & 0xff) == 0xff) {

    switch((xorshift32() >> 5) & 0x7) { // random decision which special value we are taking
      case 0: tmp.binary_value = 0x7C00; break;  // +INF
      case 1: tmp.binary_value = 0xFC00; break;  // -INF
      case 2: tmp.binary_value = 0x0000; break;  // +0
      case 3: tmp.binary_value = 0x8000; break;  // -0
      case 4: tmp.binary_value = 0x7E00; break;  // NaN
      case 5: tmp.binary_value = 0x7FFF; break;  // signaling NaN-ish
      case 6: tmp.binary_value = 0x0001; break;  // smallest subnormal
      case 7: tmp.binary_value = 0x03FF; break;  // max subnormal
      default: tmp.binary_value = 0x3555; break; // random normal
    }
  }
  else {
    tmp.binary_value = (uint16_t)(xorshift32() & 0xFFFF);
  }

  return tmp.binary_value;
}


/**********************************************************************//**
 * Generate 32-bit test data (including special values like INFINITY every now and then).
 *
 * @return Test data (32-bit).
 **************************************************************************/
uint32_t get_test_vector32(void) {

  float_conv_t tmp;

  // generate special value "every" ~256th time this function is called
  if ((xorshift32() & 0xff) == 0xff) {

    switch((xorshift32() >> 10) & 0x3) { // random decision which special value we are taking
      case  0: tmp.float_value  = +INFINITY; break;
      case  1: tmp.float_value  = -INFINITY; break;
      case  2: tmp.float_value  = +0.0f; break;
      case  3: tmp.float_value  = -0.0f; break;
      case  4: tmp.binary_value = 0x7fffffff; break;
      case  5: tmp.binary_value = 0xffffffff; break;
      case  6: tmp.float_value  = NAN; break;
      case  7: tmp.float_value  = NAN; break; // FIXME signaling_NAN?
      default: tmp.float_value  = NAN; break;
    }
  }
  else {
    tmp.binary_value = xorshift32();
  }

  return tmp.binary_value;
}


/**********************************************************************//**
 * PSEUDO-RANDOM number generator.
 *
 * @return Random data (32-bit).
 **************************************************************************/
uint32_t xorshift32(void) {

  static uint32_t x32 = 314339265;

  x32 ^= x32 << 13;
  x32 ^= x32 >> 17;
  x32 ^= x32 << 5;

  return x32;
}


/**********************************************************************//**
 * Verify results (software reference vs. actual hardware).
 *
 * @param[in] num Test case number
 * @param[in] opa Operand 1
 * @param[in] opb Operand 2
 * @param[in] ref Software reference
 * @param[in] res Actual results from hardware
 * @return zero if results are equal.
 **************************************************************************/
uint32_t verify_result(uint32_t num, uint32_t opa, uint32_t opb, uint32_t ref, uint32_t res) {

#if (SILENT_MODE == 0)
  cellrv32_uart0_printf("%u: opa = 0x%x, opb = 0x%x : ref[SW] = 0x%x vs. res[HW] = 0x%x ", num, opa, opb, ref, res);
#endif

  if (ref != res) {
#if (SILENT_MODE != 0)
    cellrv32_uart0_printf("%u: opa = 0x%x, opb = 0x%x : ref[SW] = 0x%x vs. res[HW] = 0x%x ", num, opa, opb, ref, res);
#endif
    cellrv32_uart0_printf("%c[1m[FAILED]%c[0m\n", 27, 27);
    return 1;
  }
  else {
#if (SILENT_MODE == 0)
    cellrv32_uart0_printf("%c[1m[ok]%c[0m\n", 27, 27);
#endif
    return 0;
  }
}


/**********************************************************************//**
 * Verify results (software reference vs. actual hardware).
 *
 * @param[in] num Test case number
 * @param[in] opa Operand 1
 * @param[in] opb Operand 2
 * @param[in] opc Operand 3
 * @param[in] ref Software reference
 * @param[in] res Actual results from hardware
 * @return zero if results are equal.
 **************************************************************************/
uint32_t verify_result3(uint32_t num, uint16_t opa, uint16_t opb, uint16_t opc, uint16_t ref, uint16_t res) {

#if (SILENT_MODE == 0)
  cellrv32_uart0_printf("%u: opa = 0x%x, opb = 0x%x, opc = 0x%x : ref[SW] = 0x%x vs. res[HW] = 0x%x ", num, opa, opb, opc, ref, res);
#endif

  if (ref != res) {
#if (SILENT_MODE != 0)
    cellrv32_uart0_printf("%u: opa = 0x%x, opb = 0x%x, opc = 0x%x : ref[SW] = 0x%x vs. res[HW] = 0x%x ", num, opa, opb, opc, ref, res);
#endif
    cellrv32_uart0_printf("%c[1m[FAILED]%c[0m\n", 27, 27);
    return 1;
  }
  else {
#if (SILENT_MODE == 0)
    cellrv32_uart0_printf("%c[1m[ok]%c[0m\n", 27, 27);
#endif
    return 0;
  }
}


/**********************************************************************//**
 * Print test report.
 *
 * @param[in] num_err Number or errors in this test.
 **************************************************************************/
void print_report(uint32_t num_err) {

  cellrv32_uart0_printf("Errors: %u/%u ", num_err, (uint32_t)NUM_TEST_CASES);

  if (num_err == 0) {
    cellrv32_uart0_printf("%c[1m[ok]%c[0m\n", 27, 27);
  }
  else {
    cellrv32_uart0_printf("%c[1m[FAILED]%c[0m\n", 27, 27);
  }
}