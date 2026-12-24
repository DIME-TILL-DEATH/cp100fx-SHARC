/*
 * ADSP-21489 CCES Simulator microbenchmark harness.
 * Add this file and source/nam/nam_a2_simd.c to a standalone test project.
 * Inspect each function's generated assembly; PEYEN elsewhere is not proof.
 */
#include <math.h>
#include <stdio.h>
#include "../../../source/nam/nam_a2_simd.h"
#pragma align _LONG
static float dm history[120];
#pragma align _LONG
static float pm weights[960];
#pragma align _LONG
static float pm pair_weights[960];
#pragma align _LONG
static float pm bias[8];
#pragma align _LONG
static float dm out_scalar[8], out_v2[8], out_v3[8];
static unsigned long rng=0x13579bdfUL;
static unsigned long next_rng(void){rng=(rng*1664525ul+1013904223ul)&0xfffffffful;return rng;}
static float rnd(void){return (float)((int)((next_rng()>>8)%2001ul)-1000)*0.0005f;}
static int check(unsigned int taps){
 unsigned int i,t,c,o; float ref[8];
 for(o=0;o<8;o++){float s=bias[o];for(t=0;t<taps;t++)for(c=0;c<8;c++)s+=weights[(t*8+c)*8+o]*history[t*8+c];ref[o]=s;}
 if(nam_a2_scalar_conv8_control(history,weights,bias,out_scalar,taps) ||
    nam_a2_simd_conv8(history,weights,bias,out_v2,taps) ||
    nam_a2_simd_pair_conv8(history,pair_weights,bias,out_v3,taps)) return -1;
 for(i=0;i<8;i++){float e=1.0e-5f*(1.0f+fabsf(ref[i]));if(!isfinite(out_scalar[i])||!isfinite(out_v2[i])||!isfinite(out_v3[i])||fabsf(out_scalar[i]-ref[i])>e||fabsf(out_v2[i]-ref[i])>e||fabsf(out_v3[i]-ref[i])>e)return -2;}
 return 0;
}
static unsigned long bench_empty(void)
{
    volatile unsigned int i;
    unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i) { }
    return __builtin_emuclk() - start;
}
static unsigned long bench_scalar(unsigned int taps)
{
    unsigned int i; unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        nam_a2_scalar_conv8_control(history, weights, bias, out_scalar, taps);
    return __builtin_emuclk() - start;
}
static unsigned long bench_v2(unsigned int taps)
{
    unsigned int i; unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        nam_a2_simd_conv8(history, weights, bias, out_v2, taps);
    return __builtin_emuclk() - start;
}
static unsigned long bench_v3(unsigned int taps)
{
    unsigned int i; unsigned long start = __builtin_emuclk();
    for (i = 0u; i < 4096u; ++i)
        nam_a2_simd_pair_conv8(history, pair_weights, bias, out_v3, taps);
    return __builtin_emuclk() - start;
}
static void report_stats(const char *name, unsigned int taps,
                         unsigned long (*measure)(unsigned int),
                         unsigned long overhead)
{
    unsigned int r;
    unsigned long v, min = 0xfffffffful, max = 0ul, sum = 0ul;
    for (r = 0u; r < 9u; ++r) {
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
    for (i = 0u; i < 960u; ++i) weights[i] = rnd();
    for (i = 0u; i < 8u; ++i) bias[i] = rnd();

    for (taps = 6u; taps <= 15u; taps = (taps == 6u ? 15u : 16u)) {
        unsigned long overhead;
        if (nam_a2_simd_pair_pack_weights(weights, pair_weights, taps) ||
            check(taps) != 0) return 1;

        for (i = 0u; i < 256u; ++i) {
            nam_a2_scalar_conv8_control(history, weights, bias, out_scalar, taps);
            nam_a2_simd_conv8(history, weights, bias, out_v2, taps);
            nam_a2_simd_pair_conv8(history, pair_weights, bias, out_v3, taps);
        }
        overhead = bench_empty();
        report_stats("scalar", taps, bench_scalar, overhead);
        report_stats("simd_out", taps, bench_v2, overhead);
        report_stats("pair_major", taps, bench_v3, overhead);
    }
    printf("checksum=%g\n", out_scalar[0] + out_v2[0] + out_v3[0]);
    return 0;
}
