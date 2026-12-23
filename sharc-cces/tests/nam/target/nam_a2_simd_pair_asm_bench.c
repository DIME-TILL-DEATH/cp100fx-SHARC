/*
 * ADSP-21489 CCES Cycle Accurate Simulator harness for the explicit
 * PEx/PEy output-pair kernel and its four-pair 8-channel wrapper.
 *
 * The four-pair wrapper is one complete convolution position, not a complete
 * A2 layer or model. Keep this benchmark isolated from audio/DMA callbacks.
 */
#include <stdio.h>
#include <math.h>
#include "../../../source/nam/nam_a2_simd.h"

#pragma align _LONG
static float dm history[120];
#pragma align _LONG
static float pm pair_weights[960];
#pragma align _LONG
static float dm bias_pair[2];
#pragma align _LONG
static float dm bias8[8];
#pragma align _LONG
static float dm output_pair[2];
#pragma align _LONG
static float dm output8[8];
static unsigned long rng = 0x13579bdfUL;

static unsigned long next_rng(void)
{
    rng = (rng * 1664525ul + 1013904223ul) & 0xfffffffful;
    return rng;
}

static float rnd(void)
{
    return (float)((int)((next_rng() >> 8) % 2001ul) - 1000) * 0.0005f;
}

static void scalar_pair(unsigned int pair, unsigned int taps)
{
    unsigned int n;
    float even = bias8[pair * 2u], odd = bias8[pair * 2u + 1u];
    const float *weights = pair_weights + pair * taps * 16u;
    for (n = 0u; n < taps * 8u; ++n) {
        const float h = history[n];
        even += h * weights[n * 2u];
        odd += h * weights[n * 2u + 1u];
    }
    output8[pair * 2u] = even;
    output8[pair * 2u + 1u] = odd;
}

static void scalar_conv8(unsigned int taps)
{
    unsigned int pair;
    for (pair = 0u; pair < 4u; ++pair)
        scalar_pair(pair, taps);
}

static int check(unsigned int taps)
{
    unsigned int n, pair;
    float ref[8];
    for (pair = 0u; pair < 4u; ++pair) {
        const float *weights = pair_weights + pair * taps * 16u;
        float even = bias8[pair * 2u], odd = bias8[pair * 2u + 1u];
        for (n = 0u; n < taps * 8u; ++n) {
            even += history[n] * weights[n * 2u];
            odd += history[n] * weights[n * 2u + 1u];
        }
        ref[pair * 2u] = even;
        ref[pair * 2u + 1u] = odd;
    }
    if (nam_a2_simd_pair_asm_conv8(history, pair_weights, bias8, output8, taps))
        return -1;
    for (n = 0u; n < 8u; ++n)
        if (output8[n] != output8[n] ||
            fabsf(output8[n] - ref[n]) >
                1.0e-5f * (1.0f + fabsf(ref[n])))
            return -2;
    bias_pair[0] = bias8[0];
    bias_pair[1] = bias8[1];
    if (nam_a2_simd_pair_asm_conv2(history, pair_weights,
                                   bias_pair, output_pair, taps))
        return -3;
    if (fabsf(output_pair[0] - ref[0]) > 1.0e-5f * (1.0f + fabsf(ref[0])) ||
        fabsf(output_pair[1] - ref[1]) > 1.0e-5f * (1.0f + fabsf(ref[1])))
        return -4;
    return 0;
}

static unsigned long measure_asm8(unsigned int taps)
{
    unsigned int i;
    unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        nam_a2_simd_pair_asm_conv8(history, pair_weights, bias8, output8, taps);
    return __builtin_emuclk() - start;
}

static unsigned long measure_scalar8(unsigned int taps)
{
    unsigned int i;
    unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        scalar_conv8(taps);
    return __builtin_emuclk() - start;
}

static unsigned long measure_asm2(unsigned int taps)
{
    unsigned int i;
    unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        nam_a2_simd_pair_asm_conv2(history, pair_weights,
                                   bias_pair, output_pair, taps);
    return __builtin_emuclk() - start;
}

static unsigned long measure_scalar2(unsigned int taps)
{
    unsigned int i;
    unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        scalar_pair(0u, taps);
    return __builtin_emuclk() - start;
}

typedef unsigned long (*measure_fn)(unsigned int);

static void report(const char *name, unsigned int taps,
                   measure_fn measure, unsigned long overhead)
{
    unsigned int i;
    unsigned long v, min = 0xfffffffful, max = 0ul, sum = 0ul;
    for (i = 0u; i < 9u; ++i) {
        v = measure(taps);
        v = (v > overhead) ? v - overhead : 0ul;
        if (v < min) min = v;
        if (v > max) max = v;
        sum += v;
    }
    printf("taps=%u %-12s min=%lu avg=%lu max=%lu cycles/call\\n",
           taps, name, min / 4096ul, sum / (9ul * 4096ul), max / 4096ul);
}

int main(void)
{
    unsigned int i, taps;
    for (i = 0u; i < 120u; ++i) history[i] = rnd();
    for (i = 0u; i < 960u; ++i) pair_weights[i] = rnd();
    for (i = 0u; i < 8u; ++i) bias8[i] = rnd();
    bias_pair[0] = bias8[0];
    bias_pair[1] = bias8[1];

    for (taps = 6u; taps <= 15u; taps = (taps == 6u ? 15u : 16u)) {
        volatile unsigned int j;
        unsigned long overhead, start;
        for (i = 0u; i < 256u; ++i)
            if (check(taps) != 0) return 1;
        start = __builtin_emuclk();
        for (j = 0u; j < 4096u; ++j) { }
        overhead = __builtin_emuclk() - start;
        report("scalar_pair", taps, measure_scalar2, overhead);
        report("asm_pair", taps, measure_asm2, overhead);
        report("scalar_conv8", taps, measure_scalar8, overhead);
        report("asm_conv8", taps, measure_asm8, overhead);
    }
    printf("checksum=%g\\n", output8[0] + output8[7]);
    return 0;
}
