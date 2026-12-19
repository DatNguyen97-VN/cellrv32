// ##################################################################################################
// # << CELLRV32 - RISC-V Single-Precision Floating-Point 'Zfinx' Extension Verification Program >> #
// ##################################################################################################


/**********************************************************************//**
 * @file floating_point_test/main.c
 * @author Stephan Nolting, Dat Nguyen
 * @brief Verification program for the CELLRV32 'Zfinx' extension (floating-point in x registers) using pseudo-random data as input; compares results from hardware against pure-sw reference functions.
 **************************************************************************/

#include <cellrv32.h>
#include <float.h>
#include <math.h>
#include "cellrv32_f_extension_intrinsics.h"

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
#define NUM_TEST_CASES     (1000000)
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
#define RUN_FMADDSUB_TESTS (1)
//** Run average instruction execution time test when != 0 */
#define RUN_TIMING_TESTS   (0)
/**@}*/


// Prototypes
uint32_t get_test_vector(void);
uint32_t xorshift32(void);
uint32_t verify_result(uint32_t num, uint32_t opa, uint32_t opb, uint32_t ref, uint32_t res);
uint32_t verify_result3(uint32_t num, uint32_t opa, uint32_t opb, uint32_t opc, uint32_t ref, uint32_t res);
void print_report(uint32_t num_err);


/**********************************************************************//**
 * Main function; test all available operations of the CELLRV32 'Zfinx' extensions using bit floating-point hardware intrinsics and software-only reference functions (emulation).
 *
 * @note This program requires the Zfinx CPU extension.
 *
 * @return 0 if execution was successful
 **************************************************************************/
int main() {

  uint32_t err_cnt = 0;
  uint32_t err_cnt_total = 0;
  uint32_t test_cnt = 0;
  uint32_t i = 0;
  float_conv_t opa;
  float_conv_t opb;
  float_conv_t opc;
  float_conv_t opd;
  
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
  cellrv32_uart0_printf("<<< F extension test >>>\n");

   // check if F extension is implemented at all
  if (cellrv32_cpu_csr_read(CSR_MXISA) & (1 << CSR_MISA_F)) {
    cellrv32_uart0_puts("Info: <F> extension synthesized.\n");
  } else {
    cellrv32_uart0_puts("Error! <F> extension not synthesized!\n");
    return 1;
  }

  // check if GPIO device is implemented at all
  if (cellrv32_gpio_available()) {
    cellrv32_uart0_puts("Info: <GPIO> device synthesized.\n");
  } else {
    cellrv32_uart0_puts("Error! <GPIO> device not synthesized!\n\n");
    return 1;
  }


#if (SILENT_MODE != 0)
  cellrv32_uart0_printf("SILENT_MODE enabled (only showing actual errors)\n");
#endif
  cellrv32_uart0_printf("Test cases per instruction: %u\n", (uint32_t)NUM_TEST_CASES);
  cellrv32_uart0_printf("> **Note:** Intended only for early hardware bring-up of the F extension design, not for full verification or sign-off.\n");
  
  // clear exception status word
  cellrv32_cpu_csr_write(CSR_FFLAGS, 0); // real hardware
  feclearexcept(FE_ALL_EXCEPT); // software runtime (GCC floating-point emulation)


// ----------------------------------------------------------------------------
// Load/Store Tests
// ----------------------------------------------------------------------------

#if (RUN_LOADTORE_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FLW (load) and FSW (store)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    int32_t offset = 0;
    res_hw.float_value = riscv_intrinsic_flw((uint32_t)&opa.binary_value, offset);
    riscv_intrinsic_fsw((uint32_t)&opb.binary_value, res_hw.binary_value, offset);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, opa.binary_value, opb.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Move Tests
// ----------------------------------------------------------------------------

#if (RUN_MOVE_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FMV.X.W (move float to int) and FMV.W.X (move int to float)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    res_hw.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opb.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, opa.binary_value, opb.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Conversion Tests
// ----------------------------------------------------------------------------

#if (RUN_CONV_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FCVT.S.WU (unsigned integer to float)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    res_hw.float_value = riscv_intrinsic_fcvt_swu(opa.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fcvt_swu(opa.binary_value);
    err_cnt += verify_result(i, opa.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FCVT.S.W (signed integer to float)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    res_hw.float_value = riscv_intrinsic_fcvt_sw((int32_t)opa.binary_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fcvt_sw((int32_t)opa.binary_value);
    err_cnt += verify_result(i, opa.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FCVT.WU.S (float to unsigned integer)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    res_hw.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    res_hw.binary_value = riscv_intrinsic_fcvt_wus(res_hw.float_value);
    res_sw.binary_value = riscv_emulate_fcvt_wus(opa.float_value);
    err_cnt += verify_result(i, opa.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FCVT.W.S (float to signed integer)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    res_hw.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    res_hw.binary_value = (uint32_t)riscv_intrinsic_fcvt_ws(res_hw.float_value);
    res_sw.binary_value = (uint32_t)riscv_emulate_fcvt_ws(opa.float_value);
    err_cnt += verify_result(i, opa.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Add/Sub Tests
// ----------------------------------------------------------------------------

#if (RUN_ADDSUB_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FADD.S (addition)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fadds(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fadds(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FSUB.S (subtraction)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fsubs(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fsubs(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Multiplication Tests
// ----------------------------------------------------------------------------

#if (RUN_MUL_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FMUL.S (multiplication)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fmuls(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fmuls(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Division Tests
// ----------------------------------------------------------------------------

#if (RUN_DIV_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FDIV.S (division)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fdivs(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fdivs(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif

// ----------------------------------------------------------------------------
// Square Root Tests
// ----------------------------------------------------------------------------

#if (RUN_SQRT_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FSQRT.S (square root)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {

    opa.binary_value = get_test_vector();
    opb.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    res_hw.float_value = riscv_intrinsic_fsqrts(opb.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fsqrts(opa.float_value);
    err_cnt += verify_result(i, opa.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif

// ----------------------------------------------------------------------------
// Min/Max Tests
// ----------------------------------------------------------------------------

#if (RUN_MINMAX_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FMIN.S (select minimum)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fmins(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fmins(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FMAX.S (select maximum)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fmaxs(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fmaxs(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Comparison Tests
// ----------------------------------------------------------------------------

#if (RUN_COMPARE_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FEQ.S (compare if equal)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.binary_value = riscv_intrinsic_feqs(opc.float_value, opd.float_value);
    res_sw.binary_value = riscv_emulate_feqs(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FLT.S (compare if less-than)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.binary_value = riscv_intrinsic_flts(opc.float_value, opd.float_value);
    res_sw.binary_value = riscv_emulate_flts(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FLE.S (compare if less-than-or-equal)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.binary_value = riscv_intrinsic_fles(opc.float_value, opd.float_value);
    res_sw.binary_value = riscv_emulate_fles(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Sign-Injection Tests
// ----------------------------------------------------------------------------

#if (RUN_SGNINJ_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FSGNJ.S (sign-injection)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fsgnjs(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fsgnjs(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FSGNJN.S (sign-injection NOT)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fsgnjns(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fsgnjns(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FSGNJX.S (sign-injection XOR)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();
    opc.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    opd.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    res_hw.float_value = riscv_intrinsic_fsgnjxs(opc.float_value, opd.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.float_value = riscv_emulate_fsgnjxs(opa.float_value, opb.float_value);
    err_cnt += verify_result(i, opa.binary_value, opb.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Classify Tests
// ----------------------------------------------------------------------------

#if (RUN_CLASSIFY_TESTS != 0)
  cellrv32_uart0_printf("\n#%u: FCLASS.S (classify)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)NUM_TEST_CASES; i++) {
    
    opa.binary_value = get_test_vector();
    opb.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    res_hw.binary_value = riscv_intrinsic_fclasss(opb.float_value);
    res_sw.binary_value = riscv_emulate_fclasss(opa.float_value);
    err_cnt += verify_result(i, opa.binary_value, 0, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


#if (RUN_FMADDSUB_TESTS != 0)
// ----------------------------------------------------------------------------
// Fused-Multiply Add/Sub Tests
// ----------------------------------------------------------------------------
  cellrv32_uart0_printf("\n#%u: FMADD.S (fused-multiply addition)...\n", test_cnt);
  err_cnt = 0;
  float_conv_t ope;
  float_conv_t opf;

  // operands: a*b (+/-) c
  const uint32_t fma_a[17] = {0x3f800001, 0x40000000, 0x3fc00000, 0x3dcccccd, 0x7f7fffff, 0x3f800001, 0xc2f6e979, 0x3f000000, 0x4b000001, 0x7f800000, 0x00000001, 0x00400000, 0x00800000, 0x007fffff, 0x00000001, 0x00000003, 0x00400000};
  const uint32_t fma_b[17] = {0x3fc00000, 0x40400000, 0xc0100000, 0x41200000, 0x40000000, 0x3f800001, 0x3f9d70a4, 0x3f000000, 0x3f800001, 0x00000000, 0x3f800000, 0x40000000, 0x3f000000, 0x3f800000, 0x3f000000, 0x40400000, 0x00400000};
  const uint32_t fma_c[17] = {0x33800000, 0x3f800000, 0x3f000000, 0xbf800000, 0xff7fffff, 0x3f800000, 0x41c80000, 0x3e800000, 0xcb000000, 0x3f800000, 0x00000003, 0x00000000, 0x00000000, 0x00000001, 0x00000000, 0x00800000, 0x00000001};

  // expected results
  const uint32_t fmadd_exp [17] = {0x3fc00002, 0x40e00000, 0xc0380000, 0x32800000, 0x7f7fffff, 0x40000001, 0xc2fdb3a7, 0x3f000000, 0x40000000, 0x7fc00000, 0x00000004, 0x00800000, 0x00400000, 0x00800000, 0x00000000, 0x00800009, 0x00000001};
  const uint32_t fmsub_exp [17] = {0x3fc00001, 0x40a00000, 0xc0780000, 0x40000000, 0x7f800000, 0x34800000, 0xc330d9d4, 0x00000000, 0x4b800001, 0x7fc00000, 0x80000002, 0x00800000, 0x00400000, 0x007ffffe, 0x00000000, 0x807ffff7, 0x80000001};
  const uint32_t fnmadd_exp[17] = {0xbfc00002, 0xc0e00000, 0x40380000, 0xb2800000, 0xff7fffff, 0xc0000001, 0x42fdb3a7, 0xbf000000, 0xc0000000, 0x7fc00000, 0x80000004, 0x80800000, 0x80400000, 0x80800000, 0x80000000, 0x80800009, 0x80000001};
  const uint32_t fnmsub_exp[17] = {0xbfc00001, 0xc0a00000, 0x40780000, 0xc0000000, 0xff800000, 0xb4800000, 0x4330d9d4, 0x00000000, 0xcb800001, 0x7fc00000, 0x00000002, 0x80800000, 0x80400000, 0x807ffffe, 0x80000000, 0x007ffff7, 0x00000001};

  for (i=0;i<(uint32_t)sizeof(fma_a)/sizeof(fma_a[0]); i++) {
           
    opa.binary_value = fma_a[i];
    opb.binary_value = fma_b[i];
    opc.binary_value = fma_c[i];
    opd.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    ope.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    opf.float_value = riscv_intrinsic_fmv_wx(opc.binary_value);
    res_hw.float_value = riscv_intrinsic_fmadds(opd.float_value, ope.float_value, opf.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.binary_value = fmadd_exp[i];
    err_cnt += verify_result3(i, opa.binary_value, opb.binary_value, opc.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FMSUB.S (fused-multiply subtraction)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)sizeof(fma_a)/sizeof(fma_a[0]); i++) {
    
    opa.binary_value = fma_a[i];
    opb.binary_value = fma_b[i];
    opc.binary_value = fma_c[i];
    opd.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    ope.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    opf.float_value = riscv_intrinsic_fmv_wx(opc.binary_value);
    res_hw.float_value = riscv_intrinsic_fmsubs(opd.float_value, ope.float_value, opf.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.binary_value = fmsub_exp[i];
    err_cnt += verify_result3(i, opa.binary_value, opb.binary_value, opc.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;


// ----------------------------------------------------------------------------
// Fused-Negate-Multiply Add/Sub Tests
// ----------------------------------------------------------------------------
  cellrv32_uart0_printf("\n#%u: FNNADD.S (fused-negate-multiply addition)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)sizeof(fma_a)/sizeof(fma_a[0]); i++) {
    
    opa.binary_value = fma_a[i];
    opb.binary_value = fma_b[i];
    opc.binary_value = fma_c[i];
    opd.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    ope.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    opf.float_value = riscv_intrinsic_fmv_wx(opc.binary_value);
    res_hw.float_value = riscv_intrinsic_fnmadds(opd.float_value, ope.float_value, opf.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.binary_value = fnmadd_exp[i];
    err_cnt += verify_result3(i, opa.binary_value, opb.binary_value, opc.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;

  cellrv32_uart0_printf("\n#%u: FNMSUB.S (fused-negate-multiply subtraction)...\n", test_cnt);
  err_cnt = 0;
  for (i=0;i<(uint32_t)sizeof(fma_a)/sizeof(fma_a[0]); i++) {
    
    opa.binary_value = fma_a[i];
    opb.binary_value = fma_b[i];
    opc.binary_value = fma_c[i];
    opd.float_value = riscv_intrinsic_fmv_wx(opa.binary_value);
    ope.float_value = riscv_intrinsic_fmv_wx(opb.binary_value);
    opf.float_value = riscv_intrinsic_fmv_wx(opc.binary_value);
    res_hw.float_value = riscv_intrinsic_fnmsubs(opd.float_value, ope.float_value, opf.float_value);
    res_hw.binary_value = riscv_intrinsic_fmv_xw(res_hw.binary_value);
    res_sw.binary_value = fnmsub_exp[i];
    err_cnt += verify_result3(i, opa.binary_value, opb.binary_value, opc.binary_value, res_sw.binary_value, res_hw.binary_value);
  }
  print_report(err_cnt);
  err_cnt_total += err_cnt;
  test_cnt++;
#endif


// ----------------------------------------------------------------------------
// Instruction execution timing test
// ----------------------------------------------------------------------------

#if (RUN_TIMING_TESTS != 0)

  uint32_t time_start, time_sw, time_hw;
  const uint32_t num_runs = 4096;

  cellrv32_uart0_printf("\nAverage execution time tests (%u runs)\n", num_runs);


  // signed integer to float
  cellrv32_uart0_printf("FCVT.S.W: ");
  time_sw = 0;
  time_hw = 0;
  err_cnt = 0;
  for (i=0; i<num_runs; i++) {
    opa.binary_value = get_test_vector();

    // hardware execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_hw.float_value = riscv_intrinsic_fcvt_sw((int32_t)opa.binary_value);
    }
    time_hw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;
    time_hw -= 4; // remove the 2 dummy instructions

    // software (emulation) execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_sw.float_value = riscv_emulate_fcvt_sw((int32_t)opa.binary_value);
    }
    time_sw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;

    if (res_sw.binary_value != res_hw.binary_value) {
      err_cnt++;
    }
  }

  if (err_cnt == 0) {
    cellrv32_uart0_printf("cycles[SW] = %u vs. cycles[HW] = %u\n", time_sw/num_runs, time_hw/num_runs);
  }
  else {
    cellrv32_uart0_printf("%c[1m[TEST FAILED!]%c[0m\n", 27, 27);
    err_cnt_total++;
  }


  // float to signed integer
  cellrv32_uart0_printf("FCVT.W.S: ");
  time_sw = 0;
  time_hw = 0;
  err_cnt = 0;
  for (i=0; i<num_runs; i++) {
    opa.binary_value = get_test_vector();

    // hardware execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_hw.binary_value = (uint32_t)riscv_intrinsic_fcvt_ws(opa.float_value);
    }
    time_hw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;
    time_hw -= 4; // remove the 2 dummy instructions

    // software (emulation) execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_sw.binary_value = (uint32_t)riscv_emulate_fcvt_ws(opa.float_value);
    }
    time_sw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;

    if (res_sw.binary_value != res_hw.binary_value) {
      err_cnt++;
    }
  }

  if (err_cnt == 0) {
    cellrv32_uart0_printf("cycles[SW] = %u vs. cycles[HW] = %u\n", time_sw/num_runs, time_hw/num_runs);
  }
  else {
    cellrv32_uart0_printf("%c[1m[TEST FAILED!]%c[0m\n", 27, 27);
    err_cnt_total++;
  }


  // addition
  cellrv32_uart0_printf("FADD.S:   ");
  time_sw = 0;
  time_hw = 0;
  err_cnt = 0;
  for (i=0; i<num_runs; i++) {
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();

    // hardware execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_hw.float_value = riscv_intrinsic_fadds(opa.float_value, opb.float_value);
    }
    time_hw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;
    time_hw -= 4; // remove the 2 dummy instructions

    // software (emulation) execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_sw.float_value = riscv_emulate_fadds(opa.float_value, opb.float_value);
    }
    time_sw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;

    if (res_sw.binary_value != res_hw.binary_value) {
      err_cnt++;
    }
  }

  if (err_cnt == 0) {
    cellrv32_uart0_printf("cycles[SW] = %u vs. cycles[HW] = %u\n", time_sw/num_runs, time_hw/num_runs);
  }
  else {
    cellrv32_uart0_printf("%c[1m[TEST FAILED!]%c[0m\n", 27, 27);
    err_cnt_total++;
  }


  // subtraction
  cellrv32_uart0_printf("FSUB.S:   ");
  time_sw = 0;
  time_hw = 0;
  err_cnt = 0;
  for (i=0; i<num_runs; i++) {
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();

    // hardware execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_hw.float_value = riscv_intrinsic_fsubs(opa.float_value, opb.float_value);
    }
    time_hw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;
    time_hw -= 4; // remove the 2 dummy instructions

    // software (emulation) execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_sw.float_value = riscv_emulate_fsubs(opa.float_value, opb.float_value);
    }
    time_sw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;

    if (res_sw.binary_value != res_hw.binary_value) {
      err_cnt++;
    }
  }

  if (err_cnt == 0) {
    cellrv32_uart0_printf("cycles[SW] = %u vs. cycles[HW] = %u\n", time_sw/num_runs, time_hw/num_runs);
  }
  else {
    cellrv32_uart0_printf("%c[1m[TEST FAILED!]%c[0m\n", 27, 27);
    err_cnt_total++;
  }


  // multiplication
  cellrv32_uart0_printf("FMUL.S:   ");
  time_sw = 0;
  time_hw = 0;
  err_cnt = 0;
  for (i=0; i<num_runs; i++) {
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();

    // hardware execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_hw.float_value = riscv_intrinsic_fmuls(opa.float_value, opb.float_value);
    }
    time_hw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;
    time_hw -= 4; // remove the 2 dummy instructions

    // software (emulation) execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_sw.float_value = riscv_emulate_fmuls(opa.float_value, opb.float_value);
    }
    time_sw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;

    if (res_sw.binary_value != res_hw.binary_value) {
      err_cnt++;
    }
  }

  if (err_cnt == 0) {
    cellrv32_uart0_printf("cycles[SW] = %u vs. cycles[HW] = %u\n", time_sw/num_runs, time_hw/num_runs);
  }
  else {
    cellrv32_uart0_printf("%c[1m[TEST FAILED!]%c[0m\n", 27, 27);
    err_cnt_total++;
  }


  // Max
  cellrv32_uart0_printf("FMAX.S:   ");
  time_sw = 0;
  time_hw = 0;
  err_cnt = 0;
  for (i=0; i<num_runs; i++) {
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();

    // hardware execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_hw.float_value = riscv_intrinsic_fmaxs(opa.float_value, opb.float_value);
    }
    time_hw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;
    time_hw -= 4; // remove the 2 dummy instructions

    // software (emulation) execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_sw.float_value = riscv_emulate_fmaxs(opa.float_value, opb.float_value);
    }
    time_sw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;

    if (res_sw.binary_value != res_hw.binary_value) {
      err_cnt++;
    }
  }

  if (err_cnt == 0) {
    cellrv32_uart0_printf("cycles[SW] = %u vs. cycles[HW] = %u\n", time_sw/num_runs, time_hw/num_runs);
  }
  else {
    cellrv32_uart0_printf("%c[1m[TEST FAILED!]%c[0m\n", 27, 27);
    err_cnt_total++;
  }


  // Comparison
  cellrv32_uart0_printf("FLE.S:    ");
  time_sw = 0;
  time_hw = 0;
  err_cnt = 0;
  for (i=0; i<num_runs; i++) {
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();

    // hardware execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_hw.float_value = riscv_intrinsic_fles(opa.float_value, opb.float_value);
    }
    time_hw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;
    time_hw -= 4; // remove the 2 dummy instructions

    // software (emulation) execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_sw.float_value = riscv_emulate_fles(opa.float_value, opb.float_value);
    }
    time_sw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;

    if (res_sw.binary_value != res_hw.binary_value) {
      err_cnt++;
    }
  }

  if (err_cnt == 0) {
    cellrv32_uart0_printf("cycles[SW] = %u vs. cycles[HW] = %u\n", time_sw/num_runs, time_hw/num_runs);
  }
  else {
    cellrv32_uart0_printf("%c[1m[TEST FAILED!]%c[0m\n", 27, 27);
    err_cnt_total++;
  }


  // Sign-injection
  cellrv32_uart0_printf("FSGNJX.S: ");
  time_sw = 0;
  time_hw = 0;
  err_cnt = 0;
  for (i=0; i<num_runs; i++) {
    opa.binary_value = get_test_vector();
    opb.binary_value = get_test_vector();

    // hardware execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_hw.float_value = riscv_intrinsic_fsgnjxs(opa.float_value, opb.float_value);
    }
    time_hw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;
    time_hw -= 4; // remove the 2 dummy instructions

    // software (emulation) execution time
    time_start = cellrv32_cpu_csr_read(CSR_CYCLE);
    {
      res_sw.float_value = riscv_emulate_fsgnjxs(opa.float_value, opb.float_value);
    }
    time_sw += cellrv32_cpu_csr_read(CSR_CYCLE) - time_start;

    if (res_sw.binary_value != res_hw.binary_value) {
      err_cnt++;
    }
  }

  if (err_cnt == 0) {
    cellrv32_uart0_printf("cycles[SW] = %u vs. cycles[HW] = %u\n", time_sw/num_runs, time_hw/num_runs);
  }
  else {
    cellrv32_uart0_printf("%c[1m[TEST FAILED!]%c[0m\n", 27, 27);
    err_cnt_total++;
  }
#endif


// ----------------------------------------------------------------------------
// Final report
// ----------------------------------------------------------------------------

  if (err_cnt_total != 0) {
    cellrv32_uart0_printf("\n%c[1m[F EXTENSION VERIFICATION FAILED!]%c[0m\n", 27, 27);
    cellrv32_uart0_printf("%u errors in %u test cases\n", err_cnt_total, test_cnt*(uint32_t)NUM_TEST_CASES);
    // ----------------------------------------------------------------------------
    // ShutDown Generator
    // ----------------------------------------------------------------------------
    cellrv32_gpio_port_set(0xFFFFFFFFFFFFFFFF);
    return 1;
  }
  else {
    cellrv32_uart0_printf("\n%c[1m[F EXTENSION VERIFICATION SUCCESSFUL.]%c[0m\n", 27, 27);
    // ----------------------------------------------------------------------------
    // ShutDown Generator
    // ----------------------------------------------------------------------------
    cellrv32_gpio_port_set(0xFFFFFFFFFFFFFFFF);
    return 0;
  }

}


/**********************************************************************//**
 * Generate 32-bit test data (including special values like INFINITY every now and then).
 *
 * @return Test data (32-bit).
 **************************************************************************/
uint32_t get_test_vector(void) {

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

  static uint32_t x32 = 314379260;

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
uint32_t verify_result3(uint32_t num, uint32_t opa, uint32_t opb, uint32_t opc, uint32_t ref, uint32_t res) {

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
