#ifndef NAM_A2_SIMD_H
#define NAM_A2_SIMD_H
#ifdef __cplusplus
extern "C" {
#endif

#define NAM_A2_SIMD_CHANNELS 8u
#define NAM_A2_SIMD_MAX_TAPS 15u
#if defined(NAM_A2_SIMD_HOST_TEST)
#define NAM_A2_DM
#define NAM_A2_PM
#else
#define NAM_A2_DM dm
#define NAM_A2_PM pm
#endif
#ifdef __cplusplus
#define NAM_A2_RESTRICT __restrict
#else
#define NAM_A2_RESTRICT restrict
#endif

/* Iteration 2: conventional [tap][input][output] weights, SIMD_for over output. */
int nam_a2_simd_conv8(const float NAM_A2_DM * NAM_A2_RESTRICT history,
                      const float NAM_A2_PM * NAM_A2_RESTRICT weights,
                      const float NAM_A2_PM * NAM_A2_RESTRICT bias,
                      float NAM_A2_DM * NAM_A2_RESTRICT output,
                      unsigned int taps);

/* Scalar control with identical math, weight layout and accumulation order. */
int nam_a2_scalar_conv8_control(const float NAM_A2_DM * NAM_A2_RESTRICT history,
                                const float NAM_A2_PM * NAM_A2_RESTRICT weights,
                                const float NAM_A2_PM * NAM_A2_RESTRICT bias,
                                float NAM_A2_DM * NAM_A2_RESTRICT output,
                                unsigned int taps);

/* Pack [tap][input][output] to padded [pair][tap][input][lane][guard pair]. */
int nam_a2_simd_pair_pack_weights(const float NAM_A2_PM * NAM_A2_RESTRICT source,
                                  float NAM_A2_PM * NAM_A2_RESTRICT packed,
                                  unsigned int taps);

/*
 * HX-style output-channel-pair candidate: one sample, channels 2p and 2p+1.
 * It does NOT process two time samples in parallel. CCES PE pairing is unproven.
 * Arrays are 64-bit aligned; history/output in DM, weights/bias in PM.
 * history has taps*8+1 words (one safe pipeline-prefetch guard). Packed
 * weights use taps*16+2 words per pair (one zero guard coefficient pair).
 */
int nam_a2_simd_pair_conv8(const float NAM_A2_DM * NAM_A2_RESTRICT history,
                           const float NAM_A2_PM * NAM_A2_RESTRICT pair_weights,
                           const float NAM_A2_PM * NAM_A2_RESTRICT bias,
                           float NAM_A2_DM * NAM_A2_RESTRICT output,
                           unsigned int taps);

/* Iteration 4: one adjacent output pair using explicit PEx/PEy SIMD. */
int nam_a2_simd_pair_asm_conv2(const float NAM_A2_DM *history,
                               const float NAM_A2_PM *pair_weights,
                               const float NAM_A2_DM *bias,
                               float NAM_A2_DM *output,
                               unsigned int taps);

/*
 * Dilation-aware circular-ring convolution. History is [column][8] in DM;
 * start_column identifies tap zero. Each tap advances by dilation columns
 * with wrap. Pair weights are PM; bias and output are DM.
 */
int nam_a2_simd_pair_asm_ring_conv8(
    const float NAM_A2_DM *history,
    unsigned int history_length,
    unsigned int start_column,
    unsigned int dilation,
    const float NAM_A2_PM *pair_weights,
    const float NAM_A2_DM *bias,
    float NAM_A2_DM *output,
    unsigned int taps);

/* Four sequential SIMD pairs = one complete 8-channel convolution position. */
int nam_a2_simd_pair_asm_conv8(const float NAM_A2_DM *history,
                               const float NAM_A2_PM *pair_weights,
                               const float NAM_A2_DM *bias,
                               float NAM_A2_DM *output,
                               unsigned int taps);
#undef NAM_A2_RESTRICT
#ifdef __cplusplus
}
#endif
#endif
