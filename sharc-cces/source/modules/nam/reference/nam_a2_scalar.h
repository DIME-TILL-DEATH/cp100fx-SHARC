#ifndef NAM_A2_SCALAR_H
#define NAM_A2_SCALAR_H

#include "nam_a2_ref.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NAM_A2_SCALAR_BLOCK_FRAMES 32u

typedef struct
{
    unsigned int kernel_size;
    unsigned int dilation;
    unsigned int history_length;
    unsigned int write_position;
    float *history;
    unsigned int conv_weights;
    unsigned int conv_bias;
    unsigned int input_mixin;
    unsigned int residual_weights;
    unsigned int residual_bias;
} nam_a2_scalar_layer;

typedef struct
{
    unsigned int channels;
    const float *weights;
    unsigned int weight_count;
    float *head_history;
    unsigned int head_position;
    unsigned int rechannel_weights;
    unsigned int head_weights;
    unsigned int head_bias;
    unsigned int head_scale;
    nam_a2_scalar_layer layers[NAM_A2_LAYER_COUNT];
} nam_a2_scalar_state;

/*
 * Convert Core/N2 reference-order weights into the scalar traversal layout.
 * The destination contains exactly the same number of floats as the source.
 * This is a one-time model-load operation, never an audio-callback operation.
 *
 * Packed convolution layout: [layer][tap][input][output].
 * Packed residual layout:    [layer][input][output].
 * Packed head layout:        [tap][channel].
 *
 * Returns 0 on success; negative values indicate invalid arguments/counts.
 */
int nam_a2_scalar_pack_weights(unsigned int channels,
                               const float *source,
                               unsigned int source_count,
                               float *destination,
                               unsigned int destination_count);

/* Bind caller-owned ring segments. No allocation or weight copying occurs. */
int nam_a2_scalar_init_segments(
    nam_a2_scalar_state *state,
    unsigned int channels,
    const float *packed_weights,
    unsigned int weight_count,
    float *const layer_history[NAM_A2_LAYER_COUNT],
    const unsigned int layer_history_counts[NAM_A2_LAYER_COUNT],
    float *head_history,
    unsigned int head_history_count);

void nam_a2_scalar_reset(nam_a2_scalar_state *state);

/*
 * Process up to 32 consecutive mono frames. Calls may be chained; history is
 * preserved across calls. Input and output must not overlap.
 */
int nam_a2_scalar_process_block(nam_a2_scalar_state *state,
                                const float *input,
                                float *output,
                                unsigned int frames);

#ifdef __cplusplus
}
#endif

#endif
