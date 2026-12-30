#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../../source/modules/nam/reference/nam_a2_ref.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); return 1; \
} } while (0)

static void fill_weights(float *weights, unsigned int count)
{
    unsigned int i;
    for (i = 0u; i < count; ++i)
        weights[i] = (float)((int)(i % 19u) - 9) * 0.0002f;
}

static void fill_input(float *input, unsigned int count, unsigned int seed)
{
    unsigned int i;
    for (i = 0u; i < count; ++i)
        input[i] = (float)((int)((i * 13u + seed) % 31u) - 15) * 0.03125f;
}

static int compare_reset(unsigned int channels)
{
    const unsigned int weight_count = nam_a2_ref_weight_count(channels);
    const unsigned int history_count = nam_a2_ref_history_floats(channels);
    const unsigned int frames = 97u;
    float *weights = (float *)calloc(weight_count, sizeof(float));
    float *history_a = (float *)calloc(history_count, sizeof(float));
    float *history_b = (float *)calloc(history_count, sizeof(float));
    float warmup[41];
    float probe[frames];
    float out_a[frames];
    float out_b[frames];
    nam_a2_state a;
    nam_a2_state b;
    unsigned int i;

    CHECK(weights != 0 && history_a != 0 && history_b != 0);
    fill_weights(weights, weight_count);
    fill_input(warmup, 41u, 3u);
    fill_input(probe, frames, 11u);

    CHECK(nam_a2_ref_init(&a, channels, weights, weight_count,
                          history_a, history_count) == 0);
    CHECK(nam_a2_ref_init(&b, channels, weights, weight_count,
                          history_b, history_count) == 0);

    nam_a2_ref_process(&a, warmup, out_a, 41u);
    nam_a2_ref_reset(&a);
    nam_a2_ref_process(&a, probe, out_a, frames);
    nam_a2_ref_process(&b, probe, out_b, frames);

    for (i = 0u; i < frames; ++i)
        CHECK(out_a[i] == out_b[i]);

    free(history_b);
    free(history_a);
    free(weights);
    return 0;
}

static int compare_segmented_full(void)
{
    const unsigned int channels = 8u;
    const unsigned int weight_count = nam_a2_ref_weight_count(channels);
    const unsigned int history_count = nam_a2_ref_history_floats(channels);
    const unsigned int head_count = nam_a2_ref_head_history_floats(channels);
    /* Longer than the largest ring (1196 columns), so every segment wraps. */
    const unsigned int frames = 2500u;
    float *weights = (float *)calloc(weight_count, sizeof(float));
    float *contiguous = (float *)calloc(history_count, sizeof(float));
    float *head = (float *)calloc(head_count, sizeof(float));
    float *segments[NAM_A2_LAYER_COUNT];
    unsigned int segment_counts[NAM_A2_LAYER_COUNT];
    float input[frames];
    float output_contiguous[frames];
    float output_segmented[frames];
    nam_a2_state state_contiguous;
    nam_a2_state state_segmented;
    unsigned int layer;
    unsigned int i;

    CHECK(weights != 0 && contiguous != 0 && head != 0);
    fill_weights(weights, weight_count);
    fill_input(input, frames, 29u);

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        segment_counts[layer] =
            nam_a2_ref_layer_history_floats(channels, layer);
        segments[layer] = (float *)calloc(segment_counts[layer], sizeof(float));
        CHECK(segments[layer] != 0);
    }

    CHECK(nam_a2_ref_init(&state_contiguous, channels, weights, weight_count,
                          contiguous, history_count) == 0);
    CHECK(nam_a2_ref_init_segments(
              &state_segmented, channels, weights, weight_count,
              segments, segment_counts, head, head_count) == 0);

    nam_a2_ref_process(&state_contiguous, input, output_contiguous, frames);
    nam_a2_ref_process(&state_segmented, input, output_segmented, frames);
    for (i = 0u; i < frames; ++i)
        CHECK(output_contiguous[i] == output_segmented[i]);

    nam_a2_ref_reset(&state_contiguous);
    nam_a2_ref_reset(&state_segmented);
    nam_a2_ref_process(&state_contiguous, input, output_contiguous, frames);
    nam_a2_ref_process(&state_segmented, input, output_segmented, frames);
    for (i = 0u; i < frames; ++i)
        CHECK(output_contiguous[i] == output_segmented[i]);

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
        free(segments[layer]);
    free(head);
    free(contiguous);
    free(weights);
    return 0;
}

int main(void)
{
    CHECK(nam_a2_ref_weight_count(4u) == 0u);
    CHECK(nam_a2_ref_history_floats(4u) == 0u);
    CHECK(nam_a2_ref_layer_history_floats(8u, NAM_A2_LAYER_COUNT) == 0u);
    CHECK(nam_a2_ref_head_history_floats(8u) == 128u);
    CHECK(nam_a2_ref_weight_count(3u) == 1871u);
    CHECK(nam_a2_ref_history_floats(3u) == 19110u);
    CHECK(nam_a2_ref_weight_count(8u) == 12146u);
    CHECK(nam_a2_ref_history_floats(8u) == 50960u);
    CHECK(compare_reset(3u) == 0);
    CHECK(compare_reset(8u) == 0);
    CHECK(compare_segmented_full() == 0);
    puts("A2 reference contiguous/segmented history and reset tests passed");
    return 0;
}
