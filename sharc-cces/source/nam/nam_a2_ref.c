#include "nam_a2_ref.h"

#define NAM_A2_LEAKY_SLOPE 0.01f

static const unsigned int k_kernel[NAM_A2_LAYER_COUNT] = {
    6u, 6u, 6u, 6u, 6u, 6u, 6u,
    6u, 6u, 6u, 6u, 6u, 6u, 6u,
    15u, 15u,
    6u, 6u, 6u, 6u, 6u, 6u, 6u
};

static const unsigned int k_dilation[NAM_A2_LAYER_COUNT] = {
    1u, 3u, 7u, 17u, 41u, 101u, 239u,
    1u, 3u, 7u, 17u, 41u, 101u, 239u,
    1u, 13u,
    1u, 3u, 7u, 17u, 41u, 101u, 239u
};

static unsigned int ring_length(unsigned int kernel, unsigned int dilation)
{
    return (kernel - 1u) * dilation + 1u;
}

unsigned int nam_a2_ref_weight_count(unsigned int channels)
{
    unsigned int total;
    unsigned int layer;

    if (channels != 3u && channels != 8u)
        return 0u;

    total = channels; /* input rechannel */
    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        total += channels * channels * k_kernel[layer]; /* dilated convolution */
        total += channels;                              /* convolution bias */
        total += channels;                              /* input mixin */
        total += channels * channels;                   /* residual 1x1 */
        total += channels;                              /* residual bias */
    }
    total += channels * NAM_A2_HEAD_TAPS;
    total += 2u; /* head bias and trailing head scale */
    return total;
}

unsigned int nam_a2_ref_history_floats(unsigned int channels)
{
    unsigned int total_columns = NAM_A2_HEAD_TAPS;
    unsigned int layer;

    if (channels != 3u && channels != 8u)
        return 0u;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
        total_columns += ring_length(k_kernel[layer], k_dilation[layer]);

    return total_columns * channels;
}

int nam_a2_ref_init(nam_a2_state *state,
                   unsigned int channels,
                   const float *weights,
                   unsigned int weight_count,
                   float *history_storage,
                   unsigned int history_count)
{
    unsigned int expected_weights;
    unsigned int expected_history;
    unsigned int offset;
    unsigned int layer;

    if (state == 0 || weights == 0 || history_storage == 0)
        return -1;

    expected_weights = nam_a2_ref_weight_count(channels);
    expected_history = nam_a2_ref_history_floats(channels);
    if (expected_weights == 0u || weight_count != expected_weights ||
        history_count != expected_history)
        return -2;

    state->channels = channels;
    state->weights = weights;
    state->weight_count = weight_count;
    state->history_storage = history_storage;
    state->history_count = history_count;

    offset = 0u;
    state->rechannel_weights = offset;
    offset += channels;

    offset = 0u;
    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        nam_a2_layer *entry = &state->layers[layer];
        entry->kernel_size = k_kernel[layer];
        entry->dilation = k_dilation[layer];
        entry->history_length = ring_length(entry->kernel_size, entry->dilation);
        entry->write_position = 0u;
        entry->history = history_storage + offset;
        offset += entry->history_length * channels;
    }

    /* Rebuild all weight offsets in stream order. */
    offset = channels;
    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        nam_a2_layer *entry = &state->layers[layer];
        entry->conv_weights = offset;
        offset += channels * channels * entry->kernel_size;
        entry->conv_bias = offset;
        offset += channels;
        entry->input_mixin = offset;
        offset += channels;
        entry->residual_weights = offset;
        offset += channels * channels;
        entry->residual_bias = offset;
        offset += channels;
    }

    state->head_weights = offset;
    offset += channels * NAM_A2_HEAD_TAPS;
    state->head_bias = offset++;
    state->head_scale = offset;

    state->head_history = history_storage +
                          (history_count - NAM_A2_HEAD_TAPS * channels);
    state->head_position = 0u;

    if (offset + 1u != weight_count)
        return -3;

    nam_a2_ref_reset(state);
    return 0;
}

void nam_a2_ref_reset(nam_a2_state *state)
{
    unsigned int layer;
    unsigned int i;

    if (state == 0 || state->history_storage == 0)
        return;

    for (i = 0u; i < state->history_count; ++i)
        state->history_storage[i] = 0.0f;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
        state->layers[layer].write_position = 0u;

    state->head_position = 0u;
}

static float leaky_relu(float value)
{
    return value >= 0.0f ? value : value * NAM_A2_LEAKY_SLOPE;
}

void nam_a2_ref_process(nam_a2_state *state,
                        const float *input,
                        float *output,
                        unsigned int frames)
{
    unsigned int frame;
    unsigned int layer;
    unsigned int i;
    unsigned int j;
    unsigned int k;
    const unsigned int channels = state->channels;
    const float *weights = state->weights;

    for (frame = 0u; frame < frames; ++frame)
    {
        float signal[NAM_A2_MAX_CHANNELS];
        float activation[NAM_A2_MAX_CHANNELS];
        float head_sum[NAM_A2_MAX_CHANNELS];
        const float sample = input[frame];

        for (i = 0u; i < channels; ++i)
        {
            signal[i] = weights[state->rechannel_weights + i] * sample;
            head_sum[i] = 0.0f;
        }

        for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
        {
            nam_a2_layer *entry = &state->layers[layer];
            const unsigned int length = entry->history_length;
            const unsigned int position = entry->write_position;
            float *ring = entry->history;

            for (j = 0u; j < channels; ++j)
                ring[position * channels + j] = signal[j];

            for (i = 0u; i < channels; ++i)
                activation[i] = weights[entry->conv_bias + i];

            /* Causal convolution: tap zero is oldest; final tap is current. */
            for (k = 0u; k < entry->kernel_size; ++k)
            {
                const unsigned int back =
                    (entry->kernel_size - 1u - k) * entry->dilation;
                const unsigned int column =
                    (position + length - back) % length;
                const float *history_column = ring + column * channels;

                for (j = 0u; j < channels; ++j)
                {
                    const float value = history_column[j];
                    const unsigned int row_base =
                        entry->conv_weights + j * entry->kernel_size + k;

                    for (i = 0u; i < channels; ++i)
                    {
                        const unsigned int weight_index =
                            row_base + i * channels * entry->kernel_size;
                        activation[i] += weights[weight_index] * value;
                    }
                }
            }

            for (i = 0u; i < channels; ++i)
            {
                const float mixed =
                    activation[i] + weights[entry->input_mixin + i] * sample;
                activation[i] = leaky_relu(mixed);
                head_sum[i] += activation[i];
            }

            if (layer + 1u < NAM_A2_LAYER_COUNT)
            {
                for (i = 0u; i < channels; ++i)
                {
                    float residual = weights[entry->residual_bias + i];
                    for (j = 0u; j < channels; ++j)
                    {
                        residual += weights[entry->residual_weights +
                                            i * channels + j] * activation[j];
                    }
                    signal[i] += residual;
                }
            }

            entry->write_position = position + 1u == length ? 0u : position + 1u;
        }

        for (i = 0u; i < channels; ++i)
            state->head_history[state->head_position * channels + i] = head_sum[i];

        {
            float result = weights[state->head_bias];
            for (k = 0u; k < NAM_A2_HEAD_TAPS; ++k)
            {
                const unsigned int back = NAM_A2_HEAD_TAPS - 1u - k;
                const unsigned int column =
                    (state->head_position + NAM_A2_HEAD_TAPS - back) %
                    NAM_A2_HEAD_TAPS;
                const float *history_column =
                    state->head_history + column * channels;

                for (j = 0u; j < channels; ++j)
                {
                    result += weights[state->head_weights +
                                      j * NAM_A2_HEAD_TAPS + k] *
                              history_column[j];
                }
            }
            output[frame] = result * weights[state->head_scale];
        }

        state->head_position =
            state->head_position + 1u == NAM_A2_HEAD_TAPS ?
            0u : state->head_position + 1u;
    }
}
