#include "nam_a2_scalar.h"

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

unsigned int nam_a2_scalar_weight_count(unsigned int channels)
{
    return nam_a2_ref_weight_count(channels);
}

int nam_a2_scalar_pack_weights(unsigned int channels,
                               const float *source,
                               unsigned int source_count,
                               float *destination,
                               unsigned int destination_count)
{
    unsigned int src;
    unsigned int dst;
    unsigned int layer;
    unsigned int i;
    unsigned int j;
    unsigned int k;
    const unsigned int expected = nam_a2_ref_weight_count(channels);

    if (source == 0 || destination == 0 || expected == 0u ||
        source_count != expected || destination_count != expected ||
        source == destination)
        return -1;

    /* Rechannel vector is already in the desired order. */
    for (i = 0u; i < channels; ++i)
        destination[i] = source[i];
    src = channels;
    dst = channels;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        const unsigned int kernel = k_kernel[layer];
        const unsigned int conv_count = channels * channels * kernel;

        /* Core order is [output][input][tap]; pack as [tap][input][output]. */
        for (i = 0u; i < channels; ++i)
            for (j = 0u; j < channels; ++j)
                for (k = 0u; k < kernel; ++k)
                    destination[dst + (k * channels + j) * channels + i] =
                        source[src + (i * channels + j) * kernel + k];
        src += conv_count;
        dst += conv_count;

        for (i = 0u; i < channels; ++i)
            destination[dst + i] = source[src + i];
        src += channels;
        dst += channels;

        for (i = 0u; i < channels; ++i)
            destination[dst + i] = source[src + i];
        src += channels;
        dst += channels;

        /* Core residual is [output][input]; pack as [input][output]. */
        for (j = 0u; j < channels; ++j)
            for (i = 0u; i < channels; ++i)
                destination[dst + j * channels + i] =
                    source[src + i * channels + j];
        src += channels * channels;
        dst += channels * channels;

        for (i = 0u; i < channels; ++i)
            destination[dst + i] = source[src + i];
        src += channels;
        dst += channels;
    }

    /* Core head is [channel][tap]; pack as [tap][channel]. */
    for (k = 0u; k < NAM_A2_HEAD_TAPS; ++k)
        for (j = 0u; j < channels; ++j)
            destination[dst + k * channels + j] =
                source[src + j * NAM_A2_HEAD_TAPS + k];
    src += channels * NAM_A2_HEAD_TAPS;
    dst += channels * NAM_A2_HEAD_TAPS;

    destination[dst] = source[src];
    destination[dst + 1u] = source[src + 1u];
    src += 2u;
    dst += 2u;

    return src == expected && dst == expected ? 0 : -2;
}

int nam_a2_scalar_init_segments(
    nam_a2_scalar_state *state,
    unsigned int channels,
    const float *packed_weights,
    unsigned int weight_count,
    float *const layer_history[NAM_A2_LAYER_COUNT],
    const unsigned int layer_history_counts[NAM_A2_LAYER_COUNT],
    float *head_history,
    unsigned int head_history_count)
{
    unsigned int expected;
    unsigned int offset;
    unsigned int layer;

    if (state == 0 || packed_weights == 0 || layer_history == 0 ||
        layer_history_counts == 0 || head_history == 0)
        return -1;

    expected = nam_a2_ref_weight_count(channels);
    if (expected == 0u || weight_count != expected ||
        head_history_count != nam_a2_ref_head_history_floats(channels))
        return -2;

    state->channels = channels;
    state->weights = packed_weights;
    state->weight_count = weight_count;
    state->rechannel_weights = 0u;
    offset = channels;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        nam_a2_scalar_layer *entry = &state->layers[layer];
        const unsigned int kernel = k_kernel[layer];
        const unsigned int length = ring_length(kernel, k_dilation[layer]);
        const unsigned int expected_history = length * channels;

        if (layer_history[layer] == 0 ||
            layer_history_counts[layer] != expected_history)
            return -2;

        entry->kernel_size = kernel;
        entry->dilation = k_dilation[layer];
        entry->history_length = length;
        entry->write_position = 0u;
        entry->history = layer_history[layer];
        entry->conv_weights = offset;
        offset += channels * channels * kernel;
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
    state->head_history = head_history;
    state->head_position = 0u;

    if (offset + 1u != weight_count ||
        head_history_count != nam_a2_ref_head_history_floats(channels))
        return -3;

    nam_a2_scalar_reset(state);
    return 0;
}

void nam_a2_scalar_reset(nam_a2_scalar_state *state)
{
    unsigned int layer;
    unsigned int i;

    if (state == 0 || state->head_history == 0)
        return;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        nam_a2_scalar_layer *entry = &state->layers[layer];
        const unsigned int count = entry->history_length * state->channels;
        for (i = 0u; i < count; ++i)
            entry->history[i] = 0.0f;
        entry->write_position = 0u;
    }

    for (i = 0u; i < state->channels * NAM_A2_HEAD_TAPS; ++i)
        state->head_history[i] = 0.0f;
    state->head_position = 0u;
}

static float leaky_relu(float value)
{
    return value >= 0.0f ? value : value * NAM_A2_LEAKY_SLOPE;
}

int nam_a2_scalar_process_block(nam_a2_scalar_state *state,
                                const float *input,
                                float *output,
                                unsigned int frames)
{
    unsigned int frame;
    unsigned int layer;
    unsigned int i;
    unsigned int j;
    unsigned int k;
    const unsigned int channels = state != 0 ? state->channels : 0u;
    const float *weights;

    if (state == 0 || input == 0 || output == 0 ||
        state->weights == 0 || state->head_history == 0 ||
        (channels != 3u && channels != 8u) ||
        frames > NAM_A2_SCALAR_BLOCK_FRAMES)
        return -1;

    weights = state->weights;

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
            nam_a2_scalar_layer *entry = &state->layers[layer];
            const unsigned int length = entry->history_length;
            const unsigned int position = entry->write_position;
            const unsigned int back = (entry->kernel_size - 1u) *
                                      entry->dilation;
            unsigned int column;
            float *ring = entry->history;

            for (j = 0u; j < channels; ++j)
                ring[position * channels + j] = signal[j];

            for (i = 0u; i < channels; ++i)
                activation[i] = weights[entry->conv_bias + i];

            /* Start at the oldest tap. Advance with one conditional wrap. */
            column = position >= back ? position - back :
                     position + length - back;

            for (k = 0u; k < entry->kernel_size; ++k)
            {
                const float *history_column = ring + column * channels;
                const unsigned int tap_base =
                    entry->conv_weights + k * channels * channels;

                for (j = 0u; j < channels; ++j)
                {
                    const float value = history_column[j];
                    const unsigned int input_base = tap_base + j * channels;
                    for (i = 0u; i < channels; ++i)
                        activation[i] += weights[input_base + i] * value;
                }

                column += entry->dilation;
                if (column >= length)
                    column -= length;
            }

            for (i = 0u; i < channels; ++i)
            {
                const float mixed = activation[i] +
                    weights[entry->input_mixin + i] * sample;
                activation[i] = leaky_relu(mixed);
                head_sum[i] += activation[i];
            }

            if (layer + 1u < NAM_A2_LAYER_COUNT)
            {
                float residual[NAM_A2_MAX_CHANNELS];
                for (i = 0u; i < channels; ++i)
                    residual[i] = weights[entry->residual_bias + i];

                for (j = 0u; j < channels; ++j)
                {
                    const unsigned int input_base =
                        entry->residual_weights + j * channels;
                    for (i = 0u; i < channels; ++i)
                        residual[i] += weights[input_base + i] * activation[j];
                }

                for (i = 0u; i < channels; ++i)
                    signal[i] += residual[i];
            }

            entry->write_position =
                position + 1u == length ? 0u : position + 1u;
        }

        for (i = 0u; i < channels; ++i)
            state->head_history[state->head_position * channels + i] =
                head_sum[i];

        {
            float result = weights[state->head_bias];
            column = state->head_position + 1u;
            if (column == NAM_A2_HEAD_TAPS)
                column = 0u;

            for (k = 0u; k < NAM_A2_HEAD_TAPS; ++k)
            {
                const float *history_column =
                    state->head_history + column * channels;
                const unsigned int tap_base =
                    state->head_weights + k * channels;

                for (j = 0u; j < channels; ++j)
                    result += weights[tap_base + j] * history_column[j];

                ++column;
                if (column == NAM_A2_HEAD_TAPS)
                    column = 0u;
            }
            output[frame] = result * weights[state->head_scale];
        }

        state->head_position =
            state->head_position + 1u == NAM_A2_HEAD_TAPS ?
            0u : state->head_position + 1u;
    }

    return 0;
}
