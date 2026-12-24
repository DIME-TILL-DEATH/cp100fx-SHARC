#ifndef NAM_A2_STREAM_LAYER_H
#define NAM_A2_STREAM_LAYER_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined(NAM_A2_STREAM_HOST_TEST)
#define NAM_A2_STREAM_DM
#define NAM_A2_STREAM_PM
#else
#define NAM_A2_STREAM_DM dm
#define NAM_A2_STREAM_PM pm
#endif

/*
 * Process one 8-channel A2 layer for one sample.
 *
 * history is a dilation-aware circular ring of history_length columns, each
 * column containing 8 floats. The current layer input is written at
 * *write_position before convolution, matching the scalar streaming backend.
 *
 * pair_conv_weights uses nam_a2_simd_pair_pack_weights() layout:
 * [pair][tap][input][lane][guard pair]. residual_weights uses the scalar
 * backend's [input][output] layout. Bias and input mixin are 8-word vectors.
 *
 * activation_sum is incremented by post-mixin LeakyReLU activations.
 * With apply_residual != 0, output = original input + residual transform of
 * the activation. Otherwise output receives the activation (last layer).
 *
 * The direct ring walk avoids a gathered-history scratch buffer. This is the
 * first complete-layer correctness/memory-traffic baseline; replacing its
 * MAC loop with a strided PEx/PEy kernel is a separate measured optimization.
 * All storage is caller-owned; input and output must not overlap.
 */
int nam_a2_stream_layer_process8(
    const float NAM_A2_STREAM_DM *input,
    float input_sample,
    float NAM_A2_STREAM_DM *output,
    float NAM_A2_STREAM_DM *activation_sum,
    float NAM_A2_STREAM_DM *history,
    unsigned int history_length,
    unsigned int *write_position,
    const float NAM_A2_STREAM_PM *pair_conv_weights,
    const float NAM_A2_STREAM_PM *conv_bias,
    const float NAM_A2_STREAM_PM *input_mixin,
    const float NAM_A2_STREAM_PM *residual_weights,
    const float NAM_A2_STREAM_PM *residual_bias,
    unsigned int taps,
    unsigned int dilation,
    int apply_residual);

#ifdef __cplusplus
}
#endif

#endif
