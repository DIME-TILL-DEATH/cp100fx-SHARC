#ifndef NAM_A2_SIMD_H
#define NAM_A2_SIMD_H

#ifdef __cplusplus
extern "C" {
#endif

#define NAM_A2_SIMD_CHANNELS 8u
#define NAM_A2_SIMD_MAX_TAPS 15u

/* CCES uses explicit PM/DM pointer qualifiers; host regression is unqualified. */
#if defined(NAM_A2_SIMD_HOST_TEST)
#define NAM_A2_DM
#define NAM_A2_PM
#else
#define NAM_A2_DM dm
#define NAM_A2_PM pm
#endif

/*
 * A2-Full convolution microkernel.
 * history: [tap][input_channel], oldest tap first, 8 floats per tap.
 * weights: [tap][input_channel][output_channel], output channel contiguous.
 * bias/output: [output_channel].
 *
 * The target implementation orders MAC loops as tap -> input -> output, with
 * SIMD_for on the innermost eight-output loop. Each iteration updates one
 * independent output accumulator; history_value is loaded once before the
 * output loop. Arrays history/output must be 64-bit aligned DM arrays;
 * weights/bias must be 64-bit aligned PM arrays; pointers must not overlap.
 * This kernel is for internal SRAM only. Supports A2-Full tap counts 6 and 15.
 * SIMD generation is not guaranteed by the pragma; confirm it in CCES assembly.
 */
#ifdef __cplusplus
#define NAM_A2_RESTRICT __restrict
#else
#define NAM_A2_RESTRICT restrict
#endif
int nam_a2_simd_conv8(const float NAM_A2_DM * NAM_A2_RESTRICT history,
                      const float NAM_A2_PM * NAM_A2_RESTRICT weights,
                      const float NAM_A2_PM * NAM_A2_RESTRICT bias,
                      float NAM_A2_DM * NAM_A2_RESTRICT output,
                      unsigned int taps);
#undef NAM_A2_RESTRICT

#ifdef __cplusplus
}
#endif

#endif
