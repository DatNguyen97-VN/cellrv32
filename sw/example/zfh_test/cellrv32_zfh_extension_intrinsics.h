// ########################################################################################################
// # << CELLRV32 - Intrinsics + Emulation Functions for the RISC-V "Zfh " CPU extension >>                #
// # **************************************************************************************************** #
// # The intrinsics provided by this library allow to use the hardware half-precision floating-point unit #
// # of the RISC-V Zfh CPU extension without the need for Zfh support by the compiler / toolchain.        #
// # **************************************************************************************************** #
// # The CELLRV32 Processor - https://github.com/DatNguyen97-VN/cellrv32                   (c) Dat Nguyen #
// ########################################################################################################


/**********************************************************************//**
 * @file zfh_test/cellrv32_zfh_extension_intrinsics.h
 * @author Dat Nguyen
 *
 * @brief "Intrinsic" library for the CELLRV32 half-precision floating-point registers (Zfh) extension
 * @brief Also provides emulation functions for all intrinsics (functionality re-built in pure software). The functionality of the emulation
 * @brief functions is based on the RISC-V floating-point spec.
 *
 * @note All operations from this library use the default GCC "round to nearest, ties to even" rounding mode.
 *
 * @warning This library is just a temporary fall-back until the Zfh extensions are supported by the upstream RISC-V GCC port.
 **************************************************************************/

#ifndef cellrv32_zfh_extension_intrinsics_h
#define cellrv32_zfh_extension_intrinsics_h

#define __USE_GNU

#include <fenv.h>
//#pragma STDC FENV_ACCESS ON

#define _GNU_SOURCE

#include <float.h>
#include <math.h>


/**********************************************************************//**
 * Sanity check
 **************************************************************************/
#if defined __riscv_f  || __riscv_zfh || (__riscv_flen == 32)
  #error Application programs using the Zfhinx intrinsic library have to be compiled WITHOUT the <Zfh> MARCH ISA attribute!
#endif


/**********************************************************************//**
 * Custom data type to access floating-point values as native floats and in binary representation
 **************************************************************************/
typedef union
{
  uint32_t binary_value; /**< Access as native float */
  float float_value;     /**< Access in binary representation */
} float_conv_t;


/**********************************************************************//**
 * Custom data type to access half-precision floating-point values
 **************************************************************************/
typedef union {
    uint16_t binary_value;  /**< Access as native float */
    struct {
        uint16_t frac : 10; /**< fraction */
        uint16_t exp  : 5;  /**< exponent */
        uint16_t sign : 1;  /**< signed */
    };
} float16_conv_t;


// ################################################################################################
// Helper functions
// ################################################################################################


/**********************************************************************//**
 * Convert the half-precision floating-point to the Half-precision floating-point.
 *
 * @param[in] h Source operand.
 * @return Result.
 **************************************************************************/
float half2float(uint16_t h) {
    float16_conv_t f16 = { .binary_value = h };
    union { uint32_t u; float f; } v;

    uint32_t sign = f16.sign << 31;
    uint32_t exp, frac;

    if (f16.exp == 0x1F) { // NaN or Inf
        exp = 0xFF << 23;

        // infinity
        if (!f16.frac) {
          frac = 0;
        } else if (f16.frac & 0x200) { // qNAN
          frac = 0x400000;
        } else { //sNAN
          frac = 0x200000;
        }
    } else if (f16.exp == 0) { // zero or subnormal: value = frac * 2^-24 (exact in float32)
        v.f = (float)f16.frac * 0x1p-24f;
        v.u |= sign;           // keep sign (also for -0)
        return v.f;
    } else {
        exp = (f16.exp - 15 + 127) << 23;
        frac = f16.frac << 13;
    }

    v.u = sign | exp | frac;
    return v.f;
}


/**********************************************************************//**
 * Convert the Half-precision floating-point to the half-precision floating-point.
 *
 * @param[in] f Source operand.
 * @return Result.
 **************************************************************************/
uint16_t float2half(float f) {
    union { float f; uint32_t u; } v = { f };
    uint32_t sign = (v.u >> 31) & 0x1;
    uint32_t exp  = (v.u >> 23) & 0xFF;
    uint32_t frac = v.u & 0x7FFFFF;

    uint32_t h_exp, h_frac;

    if (exp == 0xFF) {                       // NaN or Inf
        h_exp  = 0x1F;
        h_frac = (frac != 0) ? 0x200 : 0;
    } else if (exp > 0x8E) {                 // overflow -> inf
        h_exp  = 0x1F;
        h_frac = 0;
    } else if (exp >= 0x71) {                // normal half (>= 2^-14)
        h_exp = exp - 112;
        uint32_t mant = frac;
        uint32_t lsb = (mant >> 13) & 1;
        uint32_t rb  = mant & 0x1FFF;
        if (rb > 0x1000 || (rb == 0x1000 && lsb)) mant += 0x2000; // RNE
        h_frac = mant >> 13;
        if (h_frac & 0x400) {                // mantissa overflow
            h_frac = 0;
            h_exp++;
            if (h_exp >= 0x1F) { h_exp = 0x1F; }
        }
    } else if (exp >= 0x66) {                // subnormal half: 2^-25 <= |x| < 2^-14
        uint32_t m     = frac | 0x800000;    // add hidden bit
        uint32_t shift = 126 - exp;          // 14..24
        uint32_t q     = m >> shift;
        uint32_t rem   = m & ((1u << shift) - 1);
        uint32_t half  = 1u << (shift - 1);
        if (rem > half || (rem == half && (q & 1))) q++;  // RNE
        h_exp  = 0;
        h_frac = q;                          // q == 0x400 automatically becomes min normal
    } else {                                 // |x| < 2^-25 (or float zero/denormal) -> 0
        h_exp  = 0;
        h_frac = 0;
    }

    return (uint16_t)((sign << 15) | (h_exp << 10) | h_frac);
}


// ################################################################################################
// "Intrinsics"
// ################################################################################################


/**********************************************************************//**
 * Half-precision floating-point load
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] imm12 Immediate offset.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_flh(int32_t rs1, int32_t imm12) {
  
    int32_t res; 
    asm volatile (                         \
       ""                                  \
       : [output] "=r" (res)               \
       : [input_i] "r" (rs1),              \
         [input_k] "i" (imm12)             \
     );                                    \
     asm volatile (                        \
       ".word (                            \
         ((           %2 & 0xfff) << 20) | \
         ((( regnum_%1 ) & 0x01f) << 15) | \
         ((         0x01 & 0x007) << 12) | \
         ((( regnum_%0 ) & 0x01f) <<  7) | \
         ((         0x07 & 0x07f) <<  0)   \
       );"                                 \
       : "=r" (res)                        \
       : "r" (rs1),                        \
         "i" (imm12)                       \
       : "memory"
     );     
     return res;
}


/**********************************************************************//**
 * Half-precision floating-point store
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @param[in] imm12 Immediate offset.
 * @return Result.
 **************************************************************************/
inline void __attribute__ ((always_inline)) riscv_intrinsic_fsh(int32_t rs1, int32_t rs2, int32_t imm12) {

    asm volatile (                        \
       ""                                 \
       :                                  \
       : [input_i] "r" (rs1),             \
         [input_j] "r" (rs2),             \
         [input_k] "i" (imm12)            \
     );                                   \
     asm volatile (                       \
       ".word (                           \
         (((    %2 >> 5) & 0x7f) << 25) | \
         ((( regnum_%1 ) & 0x1f) << 20) | \
         ((( regnum_%0 ) & 0x1f) << 15) | \
         ((         0x01 & 0x07) << 12) | \
         ((           %2 & 0x1f) <<  7) | \
         ((         0x27 & 0x7f) <<  0)   \
       );"                                \
       :                                  \
       : "r" (rs1),                       \
         "r" (rs2),                       \
         "i" (imm12)                      \
       : "memory"
     );                                   
}


/**********************************************************************//**
 * Half-precision floating-point move floating-point value to integer register
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fmv_xh(int16_t rs1) {

  return CUSTOM_INSTR_R2_TYPE(0b1110010, 0b00000, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point move integer value to floating-point register
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fmv_hx(int32_t rs1) {

  return CUSTOM_INSTR_R2_TYPE(0b1111010, 0b00000, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point addition
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_faddh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0000010, rs2, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point subtraction
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fsubh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0000110, rs2, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point multiplication
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fmulh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0001010, rs2, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point division
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fdivh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0001110, rs2, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point square root
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fsqrth(int16_t rs1) {
 
  return CUSTOM_INSTR_R2_TYPE(0b0101110, 0b00000, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point minimum
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fminh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0010110, rs2, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point maximum
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fmaxh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0010110, rs2, rs1, 0b001, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point convert half to unsigned integer
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
inline uint32_t __attribute__ ((always_inline)) riscv_intrinsic_fcvt_wuh(int16_t rs1) {

  return CUSTOM_INSTR_R2_TYPE(0b1100010, 0b00001, rs1, 0b100, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point convert half to signed integer
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fcvt_wh(int32_t rs1) {

  return (int32_t)CUSTOM_INSTR_R2_TYPE(0b1100010, 0b00000, rs1, 0b100, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point convert unsigned integer to half
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fcvt_hwu(uint32_t rs1) {

  return (int32_t)CUSTOM_INSTR_R2_TYPE(0b1101010, 0b00001, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point convert signed integer to half
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fcvt_hw(int32_t rs1) {

  return (int32_t)CUSTOM_INSTR_R2_TYPE(0b1101010, 0b00000, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point equal comparison
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline uint32_t __attribute__ ((always_inline)) riscv_intrinsic_feqh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b1010010, rs2, rs1, 0b010, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point less-than comparison
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline uint32_t __attribute__ ((always_inline)) riscv_intrinsic_flth(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b1010010, rs2, rs1, 0b001, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point less-than-or-equal comparison
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline uint32_t __attribute__ ((always_inline)) riscv_intrinsic_fleh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b1010010, rs2, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point sign-injection
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fsgnjh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0010010, rs2, rs1, 0b000, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point sign-injection NOT
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fsgnjnh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0010010, rs2, rs1, 0b001, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point sign-injection XOR
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fsgnjxh(int16_t rs1, int16_t rs2) {

  return CUSTOM_INSTR_R3_TYPE(0b0010010, rs2, rs1, 0b010, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point number classification
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
inline uint32_t __attribute__ ((always_inline)) riscv_intrinsic_fclassh(int16_t rs1) {

  return CUSTOM_INSTR_R2_TYPE(0b1110010, 0b00000, rs1, 0b001, 0b1010011);
}


/**********************************************************************//**
 * Half-precision floating-point fused multiply-add
 *
 * @warning This instruction is not supported and should raise an illegal instruction exception when executed.
 *
 * @param[in] rs1 Source operand 1
 * @param[in] rs2 Source operand 2
 * @param[in] rs3 Source operand 3
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fmaddh(int16_t rs1, int16_t rs2, int16_t rs3) {

  return CUSTOM_INSTR_R4_TYPE(rs3, rs2, rs1, 0b000, 0b10, 0b1000011);
}


/**********************************************************************//**
 * Half-precision floating-point fused multiply-sub
 *
 * @warning This instruction is not supported and should raise an illegal instruction exception when executed.
 *
 * @param[in] rs1 Source operand 1
 * @param[in] rs2 Source operand 2
 * @param[in] rs3 Source operand 3
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fmsubh(int16_t rs1, int16_t rs2, int16_t rs3) {

  return CUSTOM_INSTR_R4_TYPE(rs3, rs2, rs1, 0b000, 0b10, 0b1000111);
}


/**********************************************************************//**
 * Half-precision floating-point fused negated multiply-sub
 *
 * @warning This instruction is not supported and should raise an illegal instruction exception when executed.
 *
 * @param[in] rs1 Source operand 1
 * @param[in] rs2 Source operand 2
 * @param[in] rs3 Source operand 3
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fnmsubh(int16_t rs1, int16_t rs2, int16_t rs3) {
 
  return CUSTOM_INSTR_R4_TYPE(rs3, rs2, rs1, 0b000, 0b10, 0b1001011);
}


/**********************************************************************//**
 * Half-precision floating-point fused negated multiply-add
 *
 * @warning This instruction is not supported and should raise an illegal instruction exception when executed.
 *
 * @param[in] rs1 Source operand 1
 * @param[in] rs2 Source operand 2
 * @param[in] rs3 Source operand 3
 * @return Result.
 **************************************************************************/
inline int32_t __attribute__ ((always_inline)) riscv_intrinsic_fnmaddh(int16_t rs1, int16_t rs2, int16_t rs3) {

  return CUSTOM_INSTR_R4_TYPE(rs3, rs2, rs1, 0b000, 0b10, 0b1001111);
}


// ################################################################################################
// Emulation functions
// ################################################################################################

/**********************************************************************//**
 * Half-precision floating-point addition
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_faddh(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  float res = opa + opb;

  // make NAN canonical
  if (fpclassify(res) == FP_NAN) {
    res = NAN;
  }

  return (res);
}


/**********************************************************************//**
 * Half-precision floating-point subtraction
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fsubh(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  float res = opa - opb;

  // make NAN canonical
  if (fpclassify(res) == FP_NAN) {
    res = NAN;
  }

  return (res);
}


/**********************************************************************//**
 * Half-precision floating-point multiplication
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fmulh(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  float res = opa * opb;
  return (res);
}


/**********************************************************************//**
 * Half-precision floating-point minimum
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fminh(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  union {
  uint32_t binary_value; /**< Access as native float */
  float    float_value;  /**< Access in binary representation */
  } tmp_a, tmp_b;

  if ((fpclassify(opa) == FP_NAN) && (fpclassify(opb) == FP_NAN)) {
    return nanf("");
  }

  if (fpclassify(opa) == FP_NAN) {
    return opb;
  }

  if (fpclassify(opb) == FP_NAN) {
    return opa;
  }

  // RISC-V spec: -0 < +0
  tmp_a.float_value = opa;
  tmp_b.float_value = opb;
  if (((tmp_a.binary_value == 0x80000000) && (tmp_b.binary_value == 0x00000000)) ||
      ((tmp_a.binary_value == 0x00000000) && (tmp_b.binary_value == 0x80000000))) {
    return -0.0f;
  }

  return fmin(opa, opb);
}


/**********************************************************************//**
 * Half-precision floating-point maximum
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fmaxh(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  union {
  uint32_t binary_value; /**< Access as native float */
  float    float_value;  /**< Access in binary representation */
  } tmp_a, tmp_b;


  if ((fpclassify(opa) == FP_NAN) && (fpclassify(opb) == FP_NAN)) {
    return nanf("");
  }

  if (fpclassify(opa) == FP_NAN) {
    return opb;
  }

  if (fpclassify(opb) == FP_NAN) {
    return opa;
  }

  // RISC-V spec: -0 < +0
  tmp_a.float_value = opa;
  tmp_b.float_value = opb;
  if (((tmp_a.binary_value == 0x80000000) && (tmp_b.binary_value == 0x00000000)) ||
      ((tmp_a.binary_value == 0x00000000) && (tmp_b.binary_value == 0x80000000))) {
    return +0.0f;
  }

  return fmax(opa, opb);
}


/**********************************************************************//**
 * Half-precision floating-point float to unsigned integer
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
uint32_t __attribute__ ((noinline)) riscv_emulate_fcvt_wuh(float rs1) {

  float opa = (rs1);

  return (uint32_t)roundf(opa);
}


/**********************************************************************//**
 * Half-precision floating-point float to signed integer
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
int32_t __attribute__ ((noinline)) riscv_emulate_fcvt_wh(float rs1) {

  float opa = (rs1);

  return (int32_t)roundf(opa);
}


/**********************************************************************//**
 * Half-precision floating-point unsigned integer to float
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fcvt_hwu(uint32_t rs1) {

  return (float)rs1;
}


/**********************************************************************//**
 * Half-precision floating-point signed integer to float
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fcvt_hw(int32_t rs1) {

  return (float)rs1;
}


/**********************************************************************//**
 * Half-precision floating-point equal comparison
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
uint32_t __attribute__ ((noinline)) riscv_emulate_feqh(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  if ((fpclassify(opa) == FP_NAN) || (fpclassify(opb) == FP_NAN)) {
    return 0;
  }

  if isless(opa, opb) {
    return 0;
  }
  else if isgreater(opa, opb) {
    return 0;
  }
  else {
    return 1;
  }
}


/**********************************************************************//**
 * Half-precision floating-point less-than comparison
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
uint32_t __attribute__ ((noinline)) riscv_emulate_flth(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  if ((fpclassify(opa) == FP_NAN) || (fpclassify(opb) == FP_NAN)) {
    return 0;
  }

  if isless(opa, opb) {
    return 1;
  }
  else {
    return 0;
  }
}


/**********************************************************************//**
 * Half-precision floating-point less-than-or-equal comparison
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
uint32_t __attribute__ ((noinline)) riscv_emulate_fleh(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  if ((fpclassify(opa) == FP_NAN) || (fpclassify(opb) == FP_NAN)) {
    return 0;
  }

  if islessequal(opa, opb) {
    return 1;
  }
  else {
    return 0;
  }
}


/**********************************************************************//**
 * Half-precision floating-point sign-injection
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
int32_t __attribute__ ((noinline)) riscv_emulate_fsgnjh(int16_t rs1, int16_t rs2) {

  uint16_t opa = (rs1);
  uint16_t opb = (rs2);

  uint16_t exp_man_a = opa & 0x7fff;
  uint16_t sign_2 = opb & 0x8000;
  int32_t res = 0;

  res = sign_2 | exp_man_a;

  return res;
}


/**********************************************************************//**
 * Half-precision floating-point sign-injection NOT
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
int32_t __attribute__ ((noinline)) riscv_emulate_fsgnjnh(int16_t rs1, int16_t rs2) {

  uint16_t opa = (rs1);
  uint16_t opb = (rs2);

  uint16_t exp_man_a = opa & 0x7fff;
  uint16_t sign_2 = opb & 0x8000;
  int32_t res = 0;

  // NOT
  if (sign_2) {
    sign_2 = 0x0000;
  } else {
    sign_2 = 0x8000;
  }

  res = sign_2 | exp_man_a;

  return res;
}


/**********************************************************************//**
 * Half-precision floating-point sign-injection XOR
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
int32_t __attribute__ ((noinline)) riscv_emulate_fsgnjxh(int16_t rs1, int16_t rs2) {

  uint16_t opa = (rs1);
  uint16_t opb = (rs2);

  uint16_t exp_man_a = opa & 0x7fff;
  uint16_t sign_1 = opa & 0x8000;
  uint16_t sign_2 = opb & 0x8000;
  int32_t res = 0;

  // XOR
  if ((!sign_1 && sign_2) || (sign_1 && !sign_2)) {
    sign_2 = 0x8000;
  } else {
    sign_2 = 0x0000;
  }

  res = sign_2 | exp_man_a;

  return res;
}


/**********************************************************************//**
 * Half-precision floating-point number classification (FCLASS.H)
 *
 * @param[in] rs1 Source operand 1 as raw IEEE binary16 bit pattern.
 * @return Result.
 **************************************************************************/
uint32_t __attribute__ ((noinline)) riscv_emulate_fclassh(uint16_t rs1) {

  // RISC-V classify result layout
  const uint32_t CLASS_NEG_INF    = 1 << 0; // negative infinity
  const uint32_t CLASS_NEG_NORM   = 1 << 1; // negative normal number
  const uint32_t CLASS_NEG_DENORM = 1 << 2; // negative subnormal number
  const uint32_t CLASS_NEG_ZERO   = 1 << 3; // negative zero
  const uint32_t CLASS_POS_ZERO   = 1 << 4; // positive zero
  const uint32_t CLASS_POS_DENORM = 1 << 5; // positive subnormal number
  const uint32_t CLASS_POS_NORM   = 1 << 6; // positive normal number
  const uint32_t CLASS_POS_INF    = 1 << 7; // positive infinity
  const uint32_t CLASS_SNAN       = 1 << 8; // signaling NaN (sNaN)
  const uint32_t CLASS_QNAN       = 1 << 9; // quiet NaN (qNaN)

  // binary16 fields: sign[15] | exponent[14:10] | mantissa[9:0]
  const uint32_t sgn = ((uint32_t)rs1 >> 15) & 1u;
  const uint32_t exp = ((uint32_t)rs1 >> 10) & 0x1Fu;
  const uint32_t man =  (uint32_t)rs1        & 0x3FFu;

  uint32_t res = 0;

  if (exp == 0x1Fu) {
    if (man == 0) { // infinity
      res |= sgn ? CLASS_NEG_INF : CLASS_POS_INF;
    }
    else { // NaN
      if ((man >> 9) & 1u) { // bit 9 (mantissa's MSB) set -> quiet NaN
        res |= CLASS_QNAN;
      }
      else {
        res |= CLASS_SNAN;
      }
    }
  }
  else if (exp == 0) {
    if (man == 0) { // zero
      res |= sgn ? CLASS_NEG_ZERO : CLASS_POS_ZERO;
    }
    else { // subnormal
      res |= sgn ? CLASS_NEG_DENORM : CLASS_POS_DENORM;
    }
  }
  else { // normal
    res |= sgn ? CLASS_NEG_NORM : CLASS_POS_NORM;
  }

  return res;
}


/**********************************************************************//**
 * Half-precision floating-point division
 *
 * @param[in] rs1 Source operand 1.
 * @param[in] rs2 Source operand 2.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fdivh(float rs1, float rs2) {

  float opa = (rs1);
  float opb = (rs2);

  float res = opa / opb;
  return (res);
}


/**********************************************************************//**
 * Half-precision floating-point square root
 *
 * @param[in] rs1 Source operand 1.
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fsqrth(float rs1) {

  float opa = (rs1);

  float res = sqrtf(opa);
  return (res);
}


/**********************************************************************//**
 * Half-precision floating-point fused multiply-add
 *
 * @warning This instruction is not supported!
 *
 * @param[in] rs1 Source operand 1
 * @param[in] rs2 Source operand 2
 * @param[in] rs3 Source operand 3
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fmaddh(float rs1, float rs2, float rs3) {

  float opa = (rs1);
  float opb = (rs2);
  float opc = (rs3);

  float res = (opa * opb) + opc;
  return (res);
}


/**********************************************************************//**
 * Half-precision floating-point fused multiply-sub
 *
 * @param[in] rs1 Source operand 1
 * @param[in] rs2 Source operand 2
 * @param[in] rs3 Source operand 3
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fmsubh(float rs1, float rs2, float rs3) {

  float opa = (rs1);
  float opb = (rs2);
  float opc = (rs3);

  float res = (opa * opb) - opc;
  return (res);
}


/**********************************************************************//**
 * Half-precision floating-point fused negated multiply-sub
 *
 * @param[in] rs1 Source operand 1
 * @param[in] rs2 Source operand 2
 * @param[in] rs3 Source operand 3
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fnmsubh(float rs1, float rs2, float rs3) {

  float opa = (rs1);
  float opb = (rs2);
  float opc = (rs3);

  float res = -(opa * opb) + opc;
  return (res);
}


/**********************************************************************//**
 * Half-precision floating-point fused negated multiply-add
 *
 * @param[in] rs1 Source operand 1
 * @param[in] rs2 Source operand 2
 * @param[in] rs3 Source operand 3
 * @return Result.
 **************************************************************************/
float __attribute__ ((noinline)) riscv_emulate_fnmaddh(float rs1, float rs2, float rs3) {

  float opa = (rs1);
  float opb = (rs2);
  float opc = (rs3);

  float res = -(opa * opb) - opc;
  return (res);
}

#endif // cellrv32_zfh_extension_intrinsics_h