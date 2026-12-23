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

    total = channels;
    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        total += channels * channels * k_kernel[layer];
        total += channels;
        total += channels;
        total += channels * channels;
        total += channels;
    }
    total += channels * NAM_A2_HEAD_TAPS;
    total += 2u;
    return total;
}

unsigned int nam_a2_ref_layer_history_floats(unsigned int channels,
                                              unsigned int layer_index)
{
    if ((channels != 3u && channels != 8u) ||
        layer_index >= NAM_A2_LAYER_COUNT)
        return 0u;

    return ring_length(k_kernel[layer_index], k_dilation[layer_index]) *
           channels;
}

unsigned int nam_a2_ref_head_history_floats(unsigned int channels)
{
    if (channels != 3u && channels != 8u)
        return 0u;
    return NAM_A2_HEAD_TAPS * channels;
}

unsigned int nam_a2_ref_history_floats(unsigned int channels)
{
    unsigned int total = nam_a2_ref_head_history_floats(channels);
    unsigned int layer;

    if (total == 0u)
        return 0u;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
        total += nam_a2_ref_layer_history_floats(channels, layer);
    return total;
}

static int bind_weight_layout(nam_a2_state *state,
                              unsigned int channels,
                              const float *weights,
                              unsigned int weight_count)
{
    unsigned int offset;
    unsigned int layer;

    state->channels = channels;
    state->weights = weights;
    state->weight_count = weight_count;
    state->rechannel_weights = 0u;

    offset = channels;
    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        nam_a2_layer *entry = &state->layers[layer];
        entry->kernel_size = k_kernel[layer];
        entry->dilation = k_dilation[layer];
        entry->history_length = ring_length(entry->kernel_size,
                                             entry->dilation);
        entry->write_position = 0u;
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

    return offset + 1u == weight_count ? 0 : -3;
}

int nam_a2_ref_init_segments(
    nam_a2_state *state,
    unsigned int channels,
    const float *weights,
    unsigned int weight_count,
    float *const layer_history[NAM_A2_LAYER_COUNT],
    const unsigned int layer_history_counts[NAM_A2_LAYER_COUNT],
    float *head_history,
    unsigned int head_history_count)
{
    unsigned int expected_weights;
    unsigned int expected_head;
    unsigned int total_history;
    unsigned int layer;
    int status;

    if (state == 0 || weights == 0 || layer_history == 0 ||
        layer_history_counts == 0 || head_history == 0)
        return -1;

    expected_weights = nam_a2_ref_weight_count(channels);
    expected_head = nam_a2_ref_head_history_floats(channels);
    if (expected_weights == 0u || weight_count != expected_weights ||
        head_history_count != expected_head)
        return -2;

    total_history = expected_head;
    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        const unsigned int expected =
            nam_a2_ref_layer_history_floats(channels, layer);
        if (layer_history[layer] == 0 ||
            layer_history_counts[layer] != expected)
            return -2;
        total_history += expected;
    }

    status = bind_weight_layout(state, channels, weights, weight_count);
    if (status != 0)
        return status;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
        state->layers[layer].history = layer_history[layer];

    state->head_history = head_history;
    state->head_position = 0u;
    state->history_count = total_history;
    nam_a2_ref_reset(state);
    return 0;
}

int nam_a2_ref_init(nam_a2_state *state,
                    unsigned int channels,
                    const float *weights,
                    unsigned int weight_count,
                    float *history_storage,
                    unsigned int history_count)
{
    float *layer_history[NAM_A2_LAYER_COUNT];
    unsigned int layer_history_counts[NAM_A2_LAYER_COUNT];
    unsigned int offset = 0u;
    unsigned int layer;
    unsigned int expected = nam_a2_ref_history_floats(channels);

    if (state == 0 || weights == 0 || history_storage == 0)
        return -1;
    if (expected == 0u || history_count != expected)
        return -2;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        layer_history_counts[layer] =
            nam_a2_ref_layer_history_floats(channels, layer);
        layer_history[layer] = history_storage + offset;
        offset += layer_history_counts[layer];
    }

    return nam_a2_ref_init_segments(
        state, channels, weights, weight_count,
        layer_history, layer_history_counts,
        history_storage + offset,
        nam_a2_ref_head_history_floats(channels));
}

void nam_a2_ref_reset(nam_a2_state *state)
{
    unsigned int layer;
    unsigned int i;

    if (state == 0 || state->head_history == 0)
        return;

    for (layer = 0u; layer < NAM_A2_LAYER_COUNT; ++layer)
    {
        nam_a2_layer *entry = &state->layers[layer];
        const unsigned int count = entry->history_length * state->channels;
        for (i = 0u; i < count; ++i)
            entry->history[i] = 0.0f;
        entry->write_position = 0u;
    }

    for (i = 0u; i < nam_a2_ref_head_history_floats(state->channels); ++i)
        state->head_history[i] = 0.0f;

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

            entry->write_position =
                position + 1u == length ? 0u : position + 1u;
        }

        for (i = 0u; i < channels; ++i)
            state->head_history[state->head_position * channels + i] =
                head_sum[i];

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
