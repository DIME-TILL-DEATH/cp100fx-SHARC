/*
 * ADSP-21489 CCES Cycle Accurate Simulator harness for the explicit
 * one-pair PEx/PEy assembly candidate.
 *
 * Add this file and source/nam/nam_a2_simd.c to a standalone CCES project.
 * The scalar and assembly variants perform identical work on one output pair.
 */
#include <stdio.h>
#include <math.h>
#include "../../../source/nam/nam_a2_simd.h"

#pragma align _LONG
static float dm history[120];
#pragma align _LONG
static float pm pair_weights[240];
#pragma align _LONG
static float dm bias[2];
#pragma align _LONG
static float dm output[2];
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

static void scalar_pair(unsigned int taps)
{
    unsigned int n;
    float even = bias[0], odd = bias[1];
    for (n = 0u; n < taps * 8u; ++n) {
        const float h = history[n];
        even += h * pair_weights[n * 2u];
        odd += h * pair_weights[n * 2u + 1u];
    }
    output[0] = even;
    output[1] = odd;
}

static int check(unsigned int taps)
{
    unsigned int n;
    float ref0 = bias[0], ref1 = bias[1];
    for (n = 0u; n < taps * 8u; ++n) {
        ref0 += history[n] * pair_weights[n * 2u];
        ref1 += history[n] * pair_weights[n * 2u + 1u];
    }
    if (nam_a2_simd_pair_asm_conv2(history, pair_weights, bias, output, taps))
        return -1;
    if (output[0] != output[0] || output[1] != output[1] ||
        fabsf(output[0] - ref0) > 1.0e-5f * (1.0f + fabsf(ref0)) ||
        fabsf(output[1] - ref1) > 1.0e-5f * (1.0f + fabsf(ref1)))
        return -2;
    return 0;
}

static unsigned long measure_asm(unsigned int taps)
{
    unsigned int i;
    unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        nam_a2_simd_pair_asm_conv2(history, pair_weights, bias, output, taps);
    return __builtin_emuclk() - start;
}

static unsigned long measure_scalar(unsigned int taps)
{
    unsigned int i;
    unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        scalar_pair(taps);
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
    printf("taps=%u %-10s min=%lu avg=%lu max=%lu cycles/call\n",
           taps, name, min / 4096ul, sum / (9ul * 4096ul), max / 4096ul);
}

int main(void)
{
    unsigned int i, taps;
    for (i = 0u; i < 120u; ++i) history[i] = rnd();
    for (i = 0u; i < 240u; ++i) pair_weights[i] = rnd();
    bias[0] = rnd();
    bias[1] = rnd();

    for (taps = 6u; taps <= 15u; taps = (taps == 6u ? 15u : 16u)) {
        volatile unsigned int j;
        unsigned long overhead, start;
        for (i = 0u; i < 256u; ++i) {
            scalar_pair(taps);
            if (check(taps) != 0) return 1;
        }
        start = __builtin_emuclk();
        for (j = 0u; j < 4096u; ++j) { }
        overhead = __builtin_emuclk() - start;
        report("scalar_pair", taps, measure_scalar, overhead);
        report("asm_pair", taps, measure_asm, overhead);
    }
    printf("checksum=%g\n", output[0] + output[1]);
    return 0;
}
