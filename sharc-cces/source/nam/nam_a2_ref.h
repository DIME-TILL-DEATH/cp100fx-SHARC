#ifndef NAM_A2_REF_H
#define NAM_A2_REF_H

/*
 * CP100FX independent portable A2 reference.
 * Project-owned implementation; no hx-stomp-nam source is copied.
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
    unsigned int history_count;
    float *head_history;
    unsigned int head_position;
    unsigned int rechannel_weights;
    unsigned int head_weights;
    unsigned int head_bias;
    unsigned int head_scale;
    nam_a2_layer layers[NAM_A2_LAYER_COUNT];
} nam_a2_state;

unsigned int nam_a2_ref_weight_count(unsigned int channels);
unsigned int nam_a2_ref_history_floats(unsigned int channels);
unsigned int nam_a2_ref_layer_history_floats(unsigned int channels,
                                              unsigned int layer_index);
unsigned int nam_a2_ref_head_history_floats(unsigned int channels);

/*
 * Compatibility initializer for one contiguous history buffer. Suitable for
 * A2-Lite and host reference tests. A2-Full target placement should use the
 * segmented initializer below because one 50,960-word object does not fit
 * the largest internal DM block in the current project LDF.
 */
int nam_a2_ref_init(nam_a2_state *state,
                    unsigned int channels,
                    const float *weights,
                    unsigned int weight_count,
                    float *history_storage,
                    unsigned int history_count);

/*
 * Target-oriented initializer. Each layer ring and the head ring may reside
 * in a different caller-owned memory section/bank. Every segment is validated
 * independently; no allocation or copying is performed.
 *
 * On ADSP-21489, separate A2-Full arrays are not enough: data defined in one
 * translation unit failed to link as one oversized block (li1040). Spread the
 * rings over several translation units (or input sections) so the linker can
 * place them in different internal blocks.
 *
 * layer_history[i] must contain exactly
 * nam_a2_ref_layer_history_floats(channels, i) floats.
 * head_history must contain exactly 16 * channels floats.
 */
int nam_a2_ref_init_segments(
    nam_a2_state *state,
    unsigned int channels,
    const float *weights,
    unsigned int weight_count,
    float *const layer_history[NAM_A2_LAYER_COUNT],
    const unsigned int layer_history_counts[NAM_A2_LAYER_COUNT],
    float *head_history,
    unsigned int head_history_count);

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
