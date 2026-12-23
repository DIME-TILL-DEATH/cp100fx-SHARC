#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../../source/nam/nam_a2_simd.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); return 1; \
} } while (0)

static unsigned long next_random(unsigned long *state)
{
    *state = (*state * 1664525ul + 1013904223ul) & 0xfffffffful;
    return *state;
}

static float sample_value(unsigned long *state)
{
    return (float)((int)((next_random(state) >> 8) % 2001ul) - 1000) * 0.0005f;
}

static int run_case(unsigned int taps, unsigned long seed)
{
    float history[NAM_A2_SIMD_MAX_TAPS * NAM_A2_SIMD_CHANNELS];
    float weights[NAM_A2_SIMD_MAX_TAPS * NAM_A2_SIMD_CHANNELS * NAM_A2_SIMD_CHANNELS];
    float bias[NAM_A2_SIMD_CHANNELS], output[NAM_A2_SIMD_CHANNELS];
    float expected[NAM_A2_SIMD_CHANNELS];
    unsigned int i, tap, input, out;

    for (i = 0u; i < NAM_A2_SIMD_MAX_TAPS * NAM_A2_SIMD_CHANNELS; ++i)
        history[i] = sample_value(&seed);
    for (i = 0u; i < NAM_A2_SIMD_MAX_TAPS * NAM_A2_SIMD_CHANNELS * NAM_A2_SIMD_CHANNELS; ++i)
        weights[i] = sample_value(&seed);
    for (i = 0u; i < NAM_A2_SIMD_CHANNELS; ++i)
        bias[i] = sample_value(&seed);

    for (out = 0u; out < NAM_A2_SIMD_CHANNELS; ++out)
    {
        float sum = bias[out];
        for (tap = 0u; tap < taps; ++tap)
            for (input = 0u; input < NAM_A2_SIMD_CHANNELS; ++input)
                sum += weights[(tap * NAM_A2_SIMD_CHANNELS + input) * NAM_A2_SIMD_CHANNELS + out] *
                       history[tap * NAM_A2_SIMD_CHANNELS + input];
        expected[out] = sum;
    }

    CHECK(nam_a2_simd_conv8(history, weights, bias, output, taps) == 0);
    for (out = 0u; out < NAM_A2_SIMD_CHANNELS; ++out)
        CHECK(fabsf(output[out] - expected[out]) <= 1.0e-6f * (1.0f + fabsf(expected[out])));
    return 0;
}

int main(void)
{
    unsigned long seed = 0x13579bdfUL;
    unsigned int iteration;
    for (iteration = 0u; iteration < 100u; ++iteration)
    {
        CHECK(run_case(6u, seed + iteration * 17ul) == 0);
        CHECK(run_case(15u, seed + iteration * 31ul) == 0);
    }
    {
        float history[NAM_A2_SIMD_MAX_TAPS * NAM_A2_SIMD_CHANNELS] = {0};
        float weights[NAM_A2_SIMD_MAX_TAPS * NAM_A2_SIMD_CHANNELS * NAM_A2_SIMD_CHANNELS] = {0};
        float bias[NAM_A2_SIMD_CHANNELS] = {0}, output[NAM_A2_SIMD_CHANNELS] = {0};
        CHECK(nam_a2_simd_conv8(history, weights, bias, output, 7u) == -1);
        CHECK(nam_a2_simd_conv8(0, weights, bias, output, 6u) == -1);
    }
    puts("A2 SIMD convolution microkernel arithmetic tests passed (host scalar path)");
    return 0;
}
