#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../source/nam/nam_a2_simd.h"
#include "../../source/nam/nam_a2_stream_layer.h"

#define CHANNELS 8u
#define MAX_TAPS 15u
#define MAX_DILATION 13u
#define MAX_RING (((MAX_TAPS - 1u) * MAX_DILATION) + 1u)
#define MAX_PAIR_WEIGHTS (4u * (MAX_TAPS * 16u + 2u))

static float history[MAX_RING * CHANNELS];
static float input[CHANNELS];
static float output[CHANNELS];
static float expected_output[CHANNELS];
static float activation_sum[CHANNELS];
static float expected_sum[CHANNELS];
static float source_conv[MAX_TAPS * CHANNELS * CHANNELS];
static float pair_conv[MAX_PAIR_WEIGHTS];
static float conv_bias[CHANNELS];
static float input_mixin[CHANNELS];
static float residual_weights[CHANNELS * CHANNELS];
static float residual_bias[CHANNELS];
static float expected_history[MAX_RING * CHANNELS];
static unsigned int rng_state = 0x6d2b79f5u;

static unsigned int next_u32(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state;
}

static float random_value(void)
{
    return ((float)((int)(next_u32() % 2001u) - 1000)) * 0.0007f;
}

static int close_enough(float actual, float expected)
{
    return fabsf(actual - expected) <= 2.0e-5f * (1.0f + fabsf(expected));
}

static int reference_step(unsigned int taps, unsigned int dilation,
                          unsigned int ring_length, unsigned int *position,
                          float sample)
{
    unsigned int i, j, k, out;
    unsigned int column;
    const unsigned int back = (taps - 1u) * dilation;
    float activation[CHANNELS];

    for (i = 0u; i < CHANNELS; ++i)
        expected_history[*position * CHANNELS + i] = input[i];

    column = *position >= back ? *position - back :
             *position + ring_length - back;

    for (out = 0u; out < CHANNELS; ++out) {
        float sum = conv_bias[out];
        unsigned int tap_column = column;
        for (k = 0u; k < taps; ++k) {
            for (j = 0u; j < CHANNELS; ++j)
                sum += expected_history[tap_column * CHANNELS + j] *
                       source_conv[(k * CHANNELS + j) * CHANNELS + out];
            tap_column += dilation;
            if (tap_column >= ring_length)
                tap_column -= ring_length;
        }
        sum += input_mixin[out] * sample;
        activation[out] = sum >= 0.0f ? sum : sum * 0.01f;
        expected_sum[out] += activation[out];
    }

    for (out = 0u; out < CHANNELS; ++out) {
        float residual = residual_bias[out];
        for (j = 0u; j < CHANNELS; ++j)
            residual += activation[j] *
                        residual_weights[j * CHANNELS + out];
        expected_output[out] = input[out] + residual;
    }

    *position = *position + 1u == ring_length ? 0u : *position + 1u;
    return 0;
}

static int run_case(unsigned int taps, unsigned int dilation)
{
    unsigned int i, frame, position = 0u, expected_position = 0u;
    const unsigned int ring_length = (taps - 1u) * dilation + 1u;
    const unsigned int history_count = ring_length * CHANNELS;

    memset(history, 0, sizeof(history));
    memset(expected_history, 0, sizeof(expected_history));
    memset(activation_sum, 0, sizeof(activation_sum));
    memset(expected_sum, 0, sizeof(expected_sum));

    for (i = 0u; i < taps * CHANNELS * CHANNELS; ++i)
        source_conv[i] = random_value();
    for (i = 0u; i < CHANNELS; ++i) {
        conv_bias[i] = random_value();
        input_mixin[i] = random_value();
        residual_bias[i] = random_value();
    }
    for (i = 0u; i < CHANNELS * CHANNELS; ++i)
        residual_weights[i] = random_value();

    if (nam_a2_simd_pair_pack_weights(source_conv, pair_conv, taps) != 0)
        return 1;

    for (frame = 0u; frame < ring_length * 3u + 11u; ++frame) {
        const float sample = random_value();
        for (i = 0u; i < CHANNELS; ++i)
            input[i] = random_value();

        reference_step(taps, dilation, ring_length, &expected_position, sample);
        if (nam_a2_stream_layer_process8(
                input, sample, output, activation_sum, history, ring_length,
                &position, pair_conv, conv_bias, input_mixin,
                residual_weights, residual_bias, taps, dilation, 1) != 0) {
            printf("stream layer returned error: taps=%u dilation=%u frame=%u\n",
                   taps, dilation, frame);
            return 2;
        }

        if (position != expected_position) {
            printf("write position mismatch: taps=%u dilation=%u frame=%u\n",
                   taps, dilation, frame);
            return 3;
        }
        for (i = 0u; i < CHANNELS; ++i) {
            if (!close_enough(output[i], expected_output[i]) ||
                !close_enough(activation_sum[i], expected_sum[i])) {
                printf("numeric mismatch: taps=%u dilation=%u frame=%u channel=%u "
                       "output=%g expected=%g sum=%g expected_sum=%g\n",
                       taps, dilation, frame, i, (double)output[i],
                       (double)expected_output[i], (double)activation_sum[i],
                       (double)expected_sum[i]);
                return 4;
            }
        }
        if (memcmp(history, expected_history,
                   history_count * sizeof(float)) != 0) {
            printf("history mismatch: taps=%u dilation=%u frame=%u\n",
                   taps, dilation, frame);
            return 5;
        }
    }

    /* Last-layer mode returns activation and still updates the ring. */
    {
        const float sample = random_value();
        unsigned int column;
        unsigned int tap;
        unsigned int input_channel;
        unsigned int channel;
        const unsigned int back = (taps - 1u) * dilation;

        for (i = 0u; i < CHANNELS; ++i) {
            input[i] = random_value();
            expected_history[expected_position * CHANNELS + i] = input[i];
        }
        column = expected_position >= back ? expected_position - back :
                 expected_position + ring_length - back;
        for (channel = 0u; channel < CHANNELS; ++channel) {
            float sum = conv_bias[channel];
            unsigned int tap_column = column;
            for (tap = 0u; tap < taps; ++tap) {
                for (input_channel = 0u; input_channel < CHANNELS;
                     ++input_channel)
                    sum += expected_history[tap_column * CHANNELS + input_channel] *
                           source_conv[(tap * CHANNELS + input_channel) *
                                       CHANNELS + channel];
                tap_column += dilation;
                if (tap_column >= ring_length)
                    tap_column -= ring_length;
            }
            sum += input_mixin[channel] * sample;
            expected_output[channel] = sum >= 0.0f ? sum : sum * 0.01f;
            expected_sum[channel] += expected_output[channel];
        }
        expected_position = expected_position + 1u == ring_length ?
                           0u : expected_position + 1u;

        if (nam_a2_stream_layer_process8(
                input, sample, output, activation_sum, history,
                ring_length, &position, pair_conv, conv_bias, input_mixin,
                0, residual_bias, taps, dilation, 0) != 0) {
            printf("last-layer mode rejected null residual weights\n");
            return 6;
        }
        if (position != expected_position) {
            printf("last-layer write position mismatch\n");
            return 7;
        }
        for (i = 0u; i < CHANNELS; ++i) {
            if (!close_enough(output[i], expected_output[i]) ||
                !close_enough(activation_sum[i], expected_sum[i])) {
                printf("last-layer activation mismatch: channel=%u\n", i);
                return 8;
            }
        }
        if (memcmp(history, expected_history,
                   history_count * sizeof(float)) != 0) {
            printf("last-layer history mismatch\n");
            return 9;
        }
    }
    return 0;
}

int main(void)
{
    int result = run_case(6u, 3u);
    if (result == 0) result = run_case(15u, 13u);
    if (result != 0) return result;
    puts("A2 streaming layer tests: PASS (6/15 taps, dilation, ring wrap)");
    return 0;
}
