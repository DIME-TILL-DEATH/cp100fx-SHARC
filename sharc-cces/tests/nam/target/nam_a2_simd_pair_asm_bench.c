/*
 * ADSP-21489 CCES Cycle Accurate Simulator harness for the explicit
 * PEx/PEy output-pair kernel and its four-pair 8-channel wrapper.
 *
 * Results are exported in g_nam_a2_simd_bench_results for inspection in
 * CCES Expressions/Memory and printed once at the end through SHARC PrimIO.
 * The printf/fflush path is deliberately outside every measured interval.
 *
 * The four-pair wrapper is one complete convolution position, not a complete
 * A2 layer or model. Keep this benchmark isolated from audio/DMA callbacks.
 */
#include <math.h>
#include <stdio.h>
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

#define NAM_A2_SIMD_BENCH_MAGIC 0x4e414d42ul
#define NAM_A2_SIMD_BENCH_RUNNING 1ul
#define NAM_A2_SIMD_BENCH_PASS 2ul
#define NAM_A2_SIMD_BENCH_FAIL 3ul
#define NAM_A2_SIMD_BENCH_VERSION 3ul
#define NAM_A2_SIMD_BENCH_BUILD_ID 0x53494d33ul

typedef struct {
    unsigned long magic;
    unsigned long version;
    unsigned long build_id;
    unsigned long status;
    unsigned long failure_taps;
    unsigned long failure_code;
    unsigned long checks_completed;
    unsigned long failure_index; /* output channel for code 2; pair index for code 5 */
    float failure_expected;
    float failure_actual;
    float checksum;
    /* [tap case: 0=6, 1=15][metric: 0=scalar pair, 1=ASM pair,
       2=scalar conv8, 3=ASM conv8][0=min, 1=average, 2=max] cycles/call */
    unsigned long cycles[2][4][3];
} nam_a2_simd_bench_results_t;

/* Global, volatile and externally visible so CCES can inspect it after exit. */
volatile nam_a2_simd_bench_results_t g_nam_a2_simd_bench_results;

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
                1.0e-5f * (1.0f + fabsf(ref[n]))) {
            g_nam_a2_simd_bench_results.failure_index = n;
            g_nam_a2_simd_bench_results.failure_expected = ref[n];
            g_nam_a2_simd_bench_results.failure_actual = output8[n];
            return -2;
        }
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

static void report(unsigned int tap_index, unsigned int metric_index,
                   unsigned int taps, measure_fn measure,
                   unsigned long overhead)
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
    g_nam_a2_simd_bench_results.cycles[tap_index][metric_index][0] =
        min / 4096ul;
    g_nam_a2_simd_bench_results.cycles[tap_index][metric_index][1] =
        sum / (9ul * 4096ul);
    g_nam_a2_simd_bench_results.cycles[tap_index][metric_index][2] =
        max / 4096ul;
}

static void print_results(void)
{
    static const char *metric_names[4] = {
        "scalar_pair", "asm_pair", "scalar_conv8", "asm_conv8"
    };
    unsigned int tap, metric;

    printf("\nNAM A2 paired-ASM simulator benchmark\n");
    printf("build_id=0x%08lx version=%lu\n",
           g_nam_a2_simd_bench_results.build_id,
           g_nam_a2_simd_bench_results.version);
    printf("status=%lu checks=%lu failure_taps=%lu failure_code=%lu\n",
           g_nam_a2_simd_bench_results.status,
           g_nam_a2_simd_bench_results.checks_completed,
           g_nam_a2_simd_bench_results.failure_taps,
           g_nam_a2_simd_bench_results.failure_code);
    printf("failure_index=%lu expected=%.9g actual=%.9g\n",
           g_nam_a2_simd_bench_results.failure_index,
           (double)g_nam_a2_simd_bench_results.failure_expected,
           (double)g_nam_a2_simd_bench_results.failure_actual);
    for (tap = 0u; tap < 2u; ++tap) {
        printf("taps=%u\n", tap == 0u ? 6u : 15u);
        for (metric = 0u; metric < 4u; ++metric) {
            printf("  %s min=%lu avg=%lu max=%lu cycles/call\n",
                   metric_names[metric],
                   g_nam_a2_simd_bench_results.cycles[tap][metric][0],
                   g_nam_a2_simd_bench_results.cycles[tap][metric][1],
                   g_nam_a2_simd_bench_results.cycles[tap][metric][2]);
        }
    }
    printf("checksum=%g\n", (double)g_nam_a2_simd_bench_results.checksum);
    fflush(stdout);
}

int main(void)
{
    unsigned int i, taps, tap_index = 0u;
    int check_result;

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

    for (i = 0u; i < 2u; ++i) {
        unsigned int j, k;
        for (j = 0u; j < 4u; ++j)
            for (k = 0u; k < 3u; ++k)
                g_nam_a2_simd_bench_results.cycles[i][j][k] = 0ul;
    }

    for (i = 0u; i < 120u; ++i) history[i] = rnd();
    for (i = 0u; i < 960u; ++i) pair_weights[i] = rnd();
    for (i = 0u; i < 8u; ++i) bias8[i] = rnd();
    bias_pair[0] = bias8[0];
    bias_pair[1] = bias8[1];

    for (taps = 6u; taps <= 15u; taps = (taps == 6u ? 15u : 16u)) {
        volatile unsigned int j;
        unsigned long overhead, start;
        for (i = 0u; i < 256u; ++i) {
            check_result = check(taps);
            if (check_result != 0) {
                g_nam_a2_simd_bench_results.failure_taps = taps;
                g_nam_a2_simd_bench_results.failure_code =
                    (unsigned long)(-check_result);
                g_nam_a2_simd_bench_results.status = NAM_A2_SIMD_BENCH_FAIL;
                g_nam_a2_simd_bench_results.magic = NAM_A2_SIMD_BENCH_MAGIC;
                print_results();
                return 1;
            }
            ++g_nam_a2_simd_bench_results.checks_completed;
        }
        start = __builtin_emuclk();
        for (j = 0u; j < 4096u; ++j) { }
        overhead = __builtin_emuclk() - start;
        report(tap_index, 0u, taps, measure_scalar2, overhead);
        report(tap_index, 1u, taps, measure_asm2, overhead);
        report(tap_index, 2u, taps, measure_scalar8, overhead);
        report(tap_index, 3u, taps, measure_asm8, overhead);
        ++tap_index;
    }

    g_nam_a2_simd_bench_results.checksum = output8[0] + output8[7];
    g_nam_a2_simd_bench_results.status = NAM_A2_SIMD_BENCH_PASS;
    /* Write magic last: it marks the result block as complete and readable. */
    g_nam_a2_simd_bench_results.magic = NAM_A2_SIMD_BENCH_MAGIC;
    print_results();
    return 0;
}
