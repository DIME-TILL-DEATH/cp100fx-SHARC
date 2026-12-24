#include "nam_a2_stream_layer.h"

#define NAM_A2_STREAM_CHANNELS 8u
#define NAM_A2_STREAM_PAIRS 4u
#define NAM_A2_STREAM_LEAKY_SLOPE 0.01f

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
    int apply_residual)
{
    unsigned int channel;
    unsigned int pair;
    unsigned int column;
    unsigned int tap;
    unsigned int input_channel;
    unsigned int position;
    unsigned int back;
    float activation[NAM_A2_STREAM_CHANNELS];
    const unsigned int pair_stride = taps * 16u + 2u;

    if (input == 0 || output == 0 || activation_sum == 0 || history == 0 ||
        write_position == 0 || pair_conv_weights == 0 || conv_bias == 0 ||
        input_mixin == 0 || residual_bias == 0 ||
        (apply_residual != 0 && residual_weights == 0) ||
        (taps != 6u && taps != 15u) || dilation == 0u ||
        history_length == 0u || *write_position >= history_length)
        return -1;

    back = (taps - 1u) * dilation;
    if (history_length <= back)
        return -2;

    position = *write_position;

    /* Store the current layer input before reading the causal tap window. */
    for (channel = 0u; channel < NAM_A2_STREAM_CHANNELS; ++channel)
        history[position * NAM_A2_STREAM_CHANNELS + channel] = input[channel];

    column = position >= back ? position - back :
             position + history_length - back;

    /*
     * Walk adjacent output pairs. For each lane, tap/input accumulation order
     * is identical to the scalar backend; no dilated history gather is made.
     */
    for (pair = 0u; pair < NAM_A2_STREAM_PAIRS; ++pair) {
        float even = conv_bias[pair * 2u];
        float odd = conv_bias[pair * 2u + 1u];
        unsigned int tap_column = column;
        const unsigned int weight_pair_base = pair * pair_stride;

        for (tap = 0u; tap < taps; ++tap) {
            const float NAM_A2_STREAM_DM *history_column =
                history + tap_column * NAM_A2_STREAM_CHANNELS;
            const unsigned int tap_weight_base = weight_pair_base + tap * 16u;

            for (input_channel = 0u; input_channel < NAM_A2_STREAM_CHANNELS;
                 ++input_channel) {
                const float value = history_column[input_channel];
                const unsigned int weight_index =
                    tap_weight_base + input_channel * 2u;
                even += value * pair_conv_weights[weight_index];
                odd += value * pair_conv_weights[weight_index + 1u];
            }

            tap_column += dilation;
            if (tap_column >= history_length)
                tap_column -= history_length;
        }

        {
            const unsigned int even_channel = pair * 2u;
            const unsigned int odd_channel = even_channel + 1u;
            const float even_mixed =
                even + input_mixin[even_channel] * input_sample;
            const float odd_mixed =
                odd + input_mixin[odd_channel] * input_sample;

            activation[even_channel] = even_mixed >= 0.0f ? even_mixed :
                                       even_mixed * NAM_A2_STREAM_LEAKY_SLOPE;
            activation[odd_channel] = odd_mixed >= 0.0f ? odd_mixed :
                                      odd_mixed * NAM_A2_STREAM_LEAKY_SLOPE;
            activation_sum[even_channel] += activation[even_channel];
            activation_sum[odd_channel] += activation[odd_channel];
        }
    }

    if (apply_residual) {
        for (channel = 0u; channel < NAM_A2_STREAM_CHANNELS; ++channel) {
            float residual = residual_bias[channel];
            for (input_channel = 0u;
                 input_channel < NAM_A2_STREAM_CHANNELS; ++input_channel) {
                residual += activation[input_channel] *
                    residual_weights[input_channel * NAM_A2_STREAM_CHANNELS +
                                     channel];
            }
            output[channel] = input[channel] + residual;
        }
    } else {
        for (channel = 0u; channel < NAM_A2_STREAM_CHANNELS; ++channel)
            output[channel] = activation[channel];
    }

    *write_position = position + 1u == history_length ? 0u : position + 1u;
    return 0;
}
