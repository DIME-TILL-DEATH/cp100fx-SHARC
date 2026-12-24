/*
 * ADSP-21489 CCES Cycle Accurate Simulator harness for explicit PEx/PEy pairs.
 * Every distinct correctness check is printed through PrimIO; the volatile
 * result block remains available in CCES Expressions/Memory. No console I/O
 * occurs inside a measured kernel interval.
 */
#include <math.h>
#include <stdio.h>
#include "../../../source/nam/nam_a2_simd.h"

#pragma align _LONG
static float dm history[121];
#pragma align _LONG
static float pm pair_weights[968];
#pragma align _LONG
static float dm bias_pair[2];
#pragma align _LONG
static float dm bias8[8];
#pragma align _LONG
static float dm output_pair[2];
#pragma align _LONG
static float dm output8[8];

#define NAM_A2_SIMD_BENCH_MAGIC 0x4e414d42ul
#define NAM_A2_SIMD_BENCH_RUNNING 1ul
#define NAM_A2_SIMD_BENCH_PASS 2ul
#define NAM_A2_SIMD_BENCH_FAIL 3ul

/* Short profile for the Cycle Accurate Simulator. */
#define NAM_A2_SIMD_CORRECTNESS_REPEATS 4u
#define NAM_A2_SIMD_MEASURE_ITERATIONS 32u
#define NAM_A2_SIMD_MEASURE_SAMPLES 3u
#define NAM_A2_SIMD_BENCH_VERSION 5ul
#define NAM_A2_SIMD_BENCH_BUILD_ID 0x53494d35ul

typedef struct {
    unsigned long magic, version, build_id, status;
    unsigned long failure_taps, failure_code, checks_completed, failure_index;
    float failure_expected, failure_actual, checksum;
    unsigned long cycles[2][4][3];
} nam_a2_simd_bench_results_t;

volatile nam_a2_simd_bench_results_t g_nam_a2_simd_bench_results;
static unsigned long rng = 0x13579bdfUL;

static unsigned int pair_stride(unsigned int taps) { return taps * 16u + 2u; }
static unsigned long next_rng(void)
{
    rng = (rng * 1664525ul + 1013904223ul) & 0xfffffffful;
    return rng;
}
static float rnd(void)
{
    return (float)((int)((next_rng() >> 8) % 2001ul) - 1000) * 0.0005f;
}
static int close_enough(float a, float b)
{
    return a == a && fabsf(a - b) <= 1.0e-5f * (1.0f + fabsf(b));
}
static void set_failure(unsigned int taps, unsigned int code, unsigned int index,
                        float expected, float actual)
{
    g_nam_a2_simd_bench_results.failure_taps = taps;
    g_nam_a2_simd_bench_results.failure_code = code;
    g_nam_a2_simd_bench_results.failure_index = index;
    g_nam_a2_simd_bench_results.failure_expected = expected;
    g_nam_a2_simd_bench_results.failure_actual = actual;
}
static void fill_random_inputs(unsigned int taps)
{
    unsigned int i, pair, n;
    for (i = 0u; i < taps * 8u; ++i) history[i] = rnd();
    history[taps * 8u] = 0.0f;
    for (pair = 0u; pair < 4u; ++pair) {
        float NAM_A2_PM *w = pair_weights + pair * pair_stride(taps);
        for (n = 0u; n < taps * 8u; ++n) {
            w[n * 2u] = rnd();
            w[n * 2u + 1u] = rnd();
        }
        w[taps * 16u] = 0.0f;
        w[taps * 16u + 1u] = 0.0f;
    }
    for (i = 0u; i < 8u; ++i) bias8[i] = rnd();
}
static int check_single_product(unsigned int taps)
{
    unsigned int i;
    const float expected[2] = { 1.75f, -3.5f };
    for (i = 0u; i < 121u; ++i) history[i] = 0.0f;
    for (i = 0u; i < 968u; ++i) pair_weights[i] = 0.0f;
    bias_pair[0] = 0.25f; bias_pair[1] = -0.5f;
    history[0] = 0.75f; pair_weights[0] = 2.0f; pair_weights[1] = -4.0f;
    if (nam_a2_simd_pair_asm_conv2(history, pair_weights, bias_pair,
                                   output_pair, taps) != 0) {
        set_failure(taps, 1u, 0u, 0.0f, 0.0f);
        printf("CHECK single_mac taps=%u FAIL: kernel returned error\n", taps);
        return -1;
    }
    for (i = 0u; i < 2u; ++i) {
        const int pass = close_enough(output_pair[i], expected[i]);
        if (!pass) {
            printf("CHECK single_mac taps=%u FAIL lane=%s expected=%.9g actual=%.9g\n",
                   taps, i == 0u ? "PEx" : "PEy", (double)expected[i],
                   (double)output_pair[i]);
            set_failure(taps, 2u, i, expected[i], output_pair[i]);
            return -1;
        }
    }
    return 0;
}
static void scalar_pair(unsigned int pair, unsigned int taps, float result[2])
{
    unsigned int n;
    const float NAM_A2_PM *w = pair_weights + pair * pair_stride(taps);
    float even = bias8[pair * 2u], odd = bias8[pair * 2u + 1u];
    for (n = 0u; n < taps * 8u; ++n) {
        even += history[n] * w[n * 2u];
        odd += history[n] * w[n * 2u + 1u];
    }
    result[0] = even; result[1] = odd;
}
static void scalar_conv8(unsigned int taps, float result[8])
{
    unsigned int p;
    for (p = 0u; p < 4u; ++p) {
        float v[2]; scalar_pair(p, taps, v);
        result[p * 2u] = v[0]; result[p * 2u + 1u] = v[1];
    }
}
static int check_direct_pair(unsigned int taps, unsigned int pair)
{
    unsigned int lane;
    float expected[2];
    const unsigned int ch = pair * 2u;
    const float NAM_A2_PM *w = pair_weights + pair * pair_stride(taps);
    scalar_pair(pair, taps, expected);
    bias_pair[0] = bias8[ch]; bias_pair[1] = bias8[ch + 1u];
    if (nam_a2_simd_pair_asm_conv2(history, w, bias_pair, output_pair, taps) != 0) {
        set_failure(taps, 3u, pair, 0.0f, 0.0f);
        printf("CHECK direct_pair taps=%u pair=%u FAIL: kernel returned error\n", taps, pair);
        return -1;
    }
    for (lane = 0u; lane < 2u; ++lane) {
        const int pass = close_enough(output_pair[lane], expected[lane]);
        if (!pass) {
            printf("CHECK direct_pair taps=%u pair=%u channel=%u lane=%s FAIL expected=%.9g actual=%.9g\n",
                   taps, pair, ch + lane, lane == 0u ? "PEx" : "PEy",
                   (double)expected[lane], (double)output_pair[lane]);
            set_failure(taps, 4u, ch + lane, expected[lane], output_pair[lane]);
            return -1;
        }
    }
    return 0;
}
static int check_conv8(unsigned int taps)
{
    unsigned int ch;
    float expected[8];
    scalar_conv8(taps, expected);
    if (nam_a2_simd_pair_asm_conv8(history, pair_weights, bias8, output8, taps) != 0) {
        set_failure(taps, 5u, 0u, 0.0f, 0.0f);
        printf("CHECK conv8 taps=%u FAIL: kernel returned error\n", taps);
        return -1;
    }
    for (ch = 0u; ch < 8u; ++ch) {
        const int pass = close_enough(output8[ch], expected[ch]);
        if (!pass) {
            printf("CHECK conv8 taps=%u channel=%u FAIL expected=%.9g actual=%.9g\n",
                   taps, ch, (double)expected[ch], (double)output8[ch]);
            set_failure(taps, 6u, ch, expected[ch], output8[ch]);
            return -1;
        }
    }
    return 0;
}
static unsigned long measure_asm8(unsigned int taps)
{
    unsigned int i; unsigned long start = __builtin_emuclk();
    for (i = 0u; i < NAM_A2_SIMD_MEASURE_ITERATIONS; ++i)
        nam_a2_simd_pair_asm_conv8(history, pair_weights, bias8, output8, taps);
    return __builtin_emuclk() - start;
}
static unsigned long measure_scalar8(unsigned int taps)
{
    unsigned int i; float result[8]; unsigned long start = __builtin_emuclk();
    for (i = 0u; i < NAM_A2_SIMD_MEASURE_ITERATIONS; ++i) scalar_conv8(taps, result);
    return __builtin_emuclk() - start;
}
static unsigned long measure_asm2(unsigned int taps)
{
    unsigned int i; unsigned long start;
    bias_pair[0] = bias8[0]; bias_pair[1] = bias8[1];
    start = __builtin_emuclk();
    for (i = 0u; i < NAM_A2_SIMD_MEASURE_ITERATIONS; ++i)
        nam_a2_simd_pair_asm_conv2(history, pair_weights, bias_pair, output_pair, taps);
    return __builtin_emuclk() - start;
}
static unsigned long measure_scalar2(unsigned int taps)
{
    unsigned int i; float result[2]; unsigned long start = __builtin_emuclk();
    for (i = 0u; i < NAM_A2_SIMD_MEASURE_ITERATIONS; ++i) scalar_pair(0u, taps, result);
    return __builtin_emuclk() - start;
}
typedef unsigned long (*measure_fn)(unsigned int);
static void report(unsigned int ti, unsigned int mi, unsigned int taps,
                   measure_fn measure, unsigned long overhead)
{
    unsigned int i; unsigned long v, min = 0xfffffffful, max = 0ul, sum = 0ul;
    for (i = 0u; i < NAM_A2_SIMD_MEASURE_SAMPLES; ++i) {
        v = measure(taps); v = v > overhead ? v - overhead : 0ul;
        if (v < min) min = v;
        if (v > max) max = v;
        sum += v;
    }
    g_nam_a2_simd_bench_results.cycles[ti][mi][0] = min / NAM_A2_SIMD_MEASURE_ITERATIONS;
    g_nam_a2_simd_bench_results.cycles[ti][mi][1] = sum / (NAM_A2_SIMD_MEASURE_SAMPLES * NAM_A2_SIMD_MEASURE_ITERATIONS);
    g_nam_a2_simd_bench_results.cycles[ti][mi][2] = max / NAM_A2_SIMD_MEASURE_ITERATIONS;
}
static void print_results(void)
{
    static const char *names[4] = {"scalar_pair","asm_pair","scalar_conv8","asm_conv8"};
    unsigned int t, m;
    printf("\nNAM A2 paired-ASM simulator benchmark\n");
    printf("build_id=0x%08lx version=%lu\n", g_nam_a2_simd_bench_results.build_id,
           g_nam_a2_simd_bench_results.version);
    printf("status=%lu checks=%lu failure_taps=%lu failure_code=%lu\n",
           g_nam_a2_simd_bench_results.status, g_nam_a2_simd_bench_results.checks_completed,
           g_nam_a2_simd_bench_results.failure_taps, g_nam_a2_simd_bench_results.failure_code);
    printf("failure_index=%lu expected=%.9g actual=%.9g\n",
           g_nam_a2_simd_bench_results.failure_index,
           (double)g_nam_a2_simd_bench_results.failure_expected,
           (double)g_nam_a2_simd_bench_results.failure_actual);
    printf("failure_code: 1=single call, 2=single mismatch, 3=pair call, 4=pair mismatch, 5=conv8 call, 6=conv8 mismatch\n");
    for (t = 0u; t < 2u; ++t) {
        printf("taps=%u\n", t == 0u ? 6u : 15u);
        for (m = 0u; m < 4u; ++m)
            printf("  %s min=%lu avg=%lu max=%lu cycles/call\n", names[m],
                   g_nam_a2_simd_bench_results.cycles[t][m][0],
                   g_nam_a2_simd_bench_results.cycles[t][m][1],
                   g_nam_a2_simd_bench_results.cycles[t][m][2]);
    }
    printf("checksum=%g\n", (double)g_nam_a2_simd_bench_results.checksum);
    fflush(stdout);
}
int main(void)
{
    unsigned int i, j, k, taps, ti = 0u;
    g_nam_a2_simd_bench_results.magic = 0ul;
    g_nam_a2_simd_bench_results.version = NAM_A2_SIMD_BENCH_VERSION;
    g_nam_a2_simd_bench_results.build_id = NAM_A2_SIMD_BENCH_BUILD_ID;
    g_nam_a2_simd_bench_results.status = NAM_A2_SIMD_BENCH_RUNNING;
    g_nam_a2_simd_bench_results.failure_taps = 0ul;
    g_nam_a2_simd_bench_results.failure_code = 0ul;
    g_nam_a2_simd_bench_results.checks_completed = 0ul;
    g_nam_a2_simd_bench_results.failure_index = 0ul;
    g_nam_a2_simd_bench_results.failure_expected = 0.0f;
    g_nam_a2_simd_bench_results.failure_actual = 0.0f;
    g_nam_a2_simd_bench_results.checksum = 0.0f;
    for (i = 0u; i < 2u; ++i)
        for (j = 0u; j < 4u; ++j)
            for (k = 0u; k < 3u; ++k)
                g_nam_a2_simd_bench_results.cycles[i][j][k] = 0ul;

    for (taps = 6u; taps <= 15u; taps = (taps == 6u ? 15u : 16u)) {
        unsigned int pair; volatile unsigned int j;
        unsigned long overhead, start;
        if (check_single_product(taps) != 0) goto failed;
        ++g_nam_a2_simd_bench_results.checks_completed;
        printf("CHECK single_mac taps=%u PASS (2 lanes)\n", taps);
        fill_random_inputs(taps);
        for (pair = 0u; pair < 4u; ++pair) {
            if (check_direct_pair(taps, pair) != 0) goto failed;
            ++g_nam_a2_simd_bench_results.checks_completed;
        }
        printf("CHECK direct_pair taps=%u PASS (4 pairs, 8 lanes)\n", taps);
        for (i = 0u; i < NAM_A2_SIMD_CORRECTNESS_REPEATS; ++i) {
            if (check_conv8(taps) != 0) goto failed;
            ++g_nam_a2_simd_bench_results.checks_completed;
        }
        printf("CHECK conv8 taps=%u PASS (4 iterations, 32 channel comparisons)\n", taps);
        fflush(stdout);
        start = __builtin_emuclk();
        for (j = 0u; j < NAM_A2_SIMD_MEASURE_ITERATIONS; ++j) { }
        overhead = __builtin_emuclk() - start;
        printf("BENCH scalar_pair taps=%u START\n", taps); fflush(stdout);
        report(ti,0u,taps,measure_scalar2,overhead);
        printf("BENCH scalar_pair taps=%u DONE\n", taps); fflush(stdout);
        printf("BENCH asm_pair taps=%u START\n", taps); fflush(stdout);
        report(ti,1u,taps,measure_asm2,overhead);
        printf("BENCH asm_pair taps=%u DONE\n", taps); fflush(stdout);
        printf("BENCH scalar_conv8 taps=%u START\n", taps); fflush(stdout);
        report(ti,2u,taps,measure_scalar8,overhead);
        printf("BENCH scalar_conv8 taps=%u DONE\n", taps); fflush(stdout);
        printf("BENCH asm_conv8 taps=%u START\n", taps); fflush(stdout);
        report(ti,3u,taps,measure_asm8,overhead);
        printf("BENCH asm_conv8 taps=%u DONE\n", taps); fflush(stdout);
        ++ti;
    }
    g_nam_a2_simd_bench_results.checksum = output8[0] + output8[7];
    g_nam_a2_simd_bench_results.status = NAM_A2_SIMD_BENCH_PASS;
    g_nam_a2_simd_bench_results.magic = NAM_A2_SIMD_BENCH_MAGIC;
    print_results();
    return 0;
failed:
    g_nam_a2_simd_bench_results.status = NAM_A2_SIMD_BENCH_FAIL;
    g_nam_a2_simd_bench_results.magic = NAM_A2_SIMD_BENCH_MAGIC;
    print_results();
    return 1;
}
