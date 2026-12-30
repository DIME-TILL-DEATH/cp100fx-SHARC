#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../../source/modules/nam/reference/nam_a2_ref.h"
#include "../../source/modules/nam/reference/nam_a2_scalar.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); return 1; \
} } while (0)

/*
 * Non-periodic weights in [-0.25, 0.25]: the output stays well above the
 * comparison tolerance, so transposed or skipped weights cannot go unnoticed.
 */
static void fill_weights(float *weights, unsigned int count)
{
    unsigned long seed = 12345ul;
    unsigned int i;
    for (i = 0u; i < count; ++i)
    {
        seed = (seed * 1103515245ul + 12345ul) & 0xfffffffful;
        weights[i] = (float)((int)((seed >> 16) % 2001ul) - 1000) * 0.00025f;
    }
}

static int compare_outputs(unsigned int channels,
                           const float *reference_output,
                           const float *scalar_output,
                           unsigned int frames)
{
    float peak = 0.0f;
    unsigned int i;

    for (i = 0u; i < frames; ++i)
        if (fabsf(reference_output[i]) > peak)
            peak = fabsf(reference_output[i]);
    CHECK(peak >= 0.05f);

    for (i = 0u; i < frames; ++i)
    {
        const float error = fabsf(reference_output[i] - scalar_output[i]);
        /* Negated so that a NaN output fails too. */
        if (!(error <= 1.0e-5f * peak))
        {
            fprintf(stderr, "channels=%u sample=%u ref=%.9g scalar=%.9g err=%.9g\n",
                    channels, i, reference_output[i], scalar_output[i], error);
            return 1;
        }
    }
    return 0;
}

static void fill_input(float *input, unsigned int count)
{
    unsigned int i;
    for (i = 0u; i < count; ++i)
        input[i] = (float)((int)((i * 17u + 5u) % 37u) - 18) * 0.025f;
}

static int compare_variant(unsigned int channels)
{
    const unsigned int frames = 2500u;
    const unsigned int weight_count = nam_a2_ref_weight_count(channels);
    const unsigned int history_count = nam_a2_ref_history_floats(channels);
    const unsigned int head_count = nam_a2_ref_head_history_floats(channels);
    float *source = (float *)calloc(weight_count, sizeof(float));
    float *packed = (float *)calloc(weight_count, sizeof(float));
    float *reference_history = (float *)calloc(history_count, sizeof(float));
    float *scalar_head = (float *)calloc(head_count, sizeof(float));
    float *input = (float *)calloc(frames, sizeof(float));
    float *reference_output = (float *)calloc(frames, sizeof(float));
    float *scalar_output = (float *)calloc(frames, sizeof(float));
    float *segments[NAM_A2_LAYER_COUNT];
    unsigned int segment_counts[NAM_A2_LAYER_COUNT];
    nam_a2_state reference;
    nam_a2_scalar_state scalar;
    unsigned int layer;
    unsigned int i;

    CHECK(source && packed && reference_history && scalar_head && input &&
          reference_output && scalar_output);
    fill_weights(source, weight_count);
    fill_input(input, frames);
    CHECK(nam_a2_scalar_pack_weights(channels, source, weight_count,
                                     packed, weight_count) == 0);

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        segment_counts[layer] =
            nam_a2_ref_layer_history_floats(channels, layer);
        segments[layer] = (float *)calloc(segment_counts[layer], sizeof(float));
        CHECK(segments[layer] != 0);
        CHECK(segment_counts[layer] / channels < frames);
    }

    CHECK(nam_a2_ref_init(&reference, channels, source, weight_count,
                          reference_history, history_count) == 0);
    CHECK(nam_a2_scalar_init_segments(
              &scalar, channels, packed, weight_count,
              segments, segment_counts, scalar_head, head_count) == 0);

    nam_a2_ref_process(&reference, input, reference_output, frames);

    for (i = 0u; i < frames; i += NAM_A2_SCALAR_BLOCK_FRAMES)
    {
        const unsigned int remaining = frames - i;
        const unsigned int block = remaining < NAM_A2_SCALAR_BLOCK_FRAMES ?
                                   remaining : NAM_A2_SCALAR_BLOCK_FRAMES;
        CHECK(nam_a2_scalar_process_block(
                  &scalar, input + i, scalar_output + i, block) == 0);
    }

    CHECK(compare_outputs(channels, reference_output, scalar_output,
                          frames) == 0);

    nam_a2_ref_reset(&reference);
    nam_a2_scalar_reset(&scalar);
    nam_a2_ref_process(&reference, input, reference_output, frames);
    for (i = 0u; i < frames; i += NAM_A2_SCALAR_BLOCK_FRAMES)
    {
        const unsigned int remaining = frames - i;
        const unsigned int block = remaining < NAM_A2_SCALAR_BLOCK_FRAMES ?
                                   remaining : NAM_A2_SCALAR_BLOCK_FRAMES;
        CHECK(nam_a2_scalar_process_block(
                  &scalar, input + i, scalar_output + i, block) == 0);
    }
    CHECK(compare_outputs(channels, reference_output, scalar_output,
                          frames) == 0);

    CHECK(nam_a2_scalar_process_block(&scalar, input, scalar_output,
                                      NAM_A2_SCALAR_BLOCK_FRAMES + 1u) == -1);

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
        free(segments[layer]);
    free(scalar_output);
    free(reference_output);
    free(input);
    free(scalar_head);
    free(reference_history);
    free(packed);
    free(source);
    return 0;
}

int main(void)
{
    CHECK(compare_variant(3u) == 0);
    CHECK(compare_variant(8u) == 0);
    puts("A2 scalar kernel matches reference for Lite/Full across ring wraps and 32-frame blocks");
    return 0;
}
