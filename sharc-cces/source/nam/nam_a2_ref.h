#ifndef NAM_A2_REF_H
#define NAM_A2_REF_H

/*
 * CP100FX independent portable A2 reference.
 *
 * This is project-owned code. It implements the A2-Lite/A2-Full computation
 * contract documented in nam/docs/a2-lite-math-mapping.md. It does not include
 * or copy source from hx-stomp-nam.
 */

#ifdef __cplusplus
extern "C" {
#endif

#define NAM_A2_LAYER_COUNT 23u
#define NAM_A2_HEAD_TAPS 16u
#define NAM_A2_MAX_CHANNELS 8u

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
} nam_a2_layer;

typedef struct
{
    unsigned int channels;
    const float *weights;
    unsigned int weight_count;
    float *history_storage;
    unsigned int history_count;
    float *head_history;
    unsigned int head_position;
    unsigned int rechannel_weights;
    unsigned int head_weights;
    unsigned int head_bias;
    unsigned int head_scale;
    nam_a2_layer layers[NAM_A2_LAYER_COUNT];
} nam_a2_state;

/* Return zero for unsupported channel counts. */
unsigned int nam_a2_ref_weight_count(unsigned int channels);
unsigned int nam_a2_ref_history_floats(unsigned int channels);

/*
 * Bind caller-owned weights and history memory. No allocation is performed.
 * Valid channels are 3 (A2-Lite) and 8 (A2-Full).
 */
int nam_a2_ref_init(nam_a2_state *state,
                   unsigned int channels,
                   const float *weights,
                   unsigned int weight_count,
                   float *history_storage,
                   unsigned int history_count);

void nam_a2_ref_reset(nam_a2_state *state);

/* Streaming mono inference. Input/output may not overlap. */
void nam_a2_ref_process(nam_a2_state *state,
                        const float *input,
                        float *output,
                        unsigned int frames);

#ifdef __cplusplus
}
#endif

#endif
