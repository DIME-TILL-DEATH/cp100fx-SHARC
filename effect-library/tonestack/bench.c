/* Standalone benchmark, not linked to the production DSP. For CCES define
 * TS_TARGET_SHARC and run this as a separate ADSP-21489 Release executable. */
#include "tonestack.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef TS_TARGET_SHARC
static unsigned ticks(void){return __builtin_emuclk();}
#define TICKS_PER_SECOND 0u /* report EMUCLK cycles; do not assume clock */
#else
#include <time.h>
static unsigned ticks(void){return (unsigned)clock();}
#define TICKS_PER_SECOND CLOCKS_PER_SEC
#endif
#define FRAMES 32u
#define BLOCKS 4096u
#define PREP_REPEATS 32u
#define CASES 20u

typedef struct { unsigned min,max;double mean; } bench_stats;
typedef struct {
    unsigned mode,algorithm,extreme,ok,transition_max;
    bench_stats preparation,steady;
    double rounded_peak_db;
} bench_result;
/* Debugger-visible results belong to the standalone executable only. */
volatile bench_result ts_bench_results[CASES];
volatile unsigned ts_bench_done,ts_bench_timer_overhead,ts_bench_gain_max;
volatile float ts_bench_sink;
static void record(bench_stats *s,unsigned value,unsigned n)
{
    if(!n||value<s->min)s->min=value;
    if(value>s->max)s->max=value;
    s->mean+=((double)value-s->mean)/(n+1);
}
int main(void)
{
    const double fs=48828.125;
    const ts_knobs center={10,10,10},extreme={0,0,0},target={20,10,20};
    float input[FRAMES],block[FRAMES];unsigned index=0;
    for(unsigned i=0;i<FRAMES;++i)input[i]=(float)(.02*sin(6.283185307179586*i/FRAMES));
    unsigned start=ticks();ts_bench_timer_overhead=ticks()-start;
    for(int m=TS_LINEAR_PRE;m<=TS_MARK;++m)for(int a=0;a<2;++a)for(int e=0;e<2;++e){
        bench_result result={0};ts_config c,off;ts_design_info info;ts_history h;ts_instance state;
        result.mode=(unsigned)m;result.algorithm=(unsigned)a;result.extreme=(unsigned)e;
        for(unsigned n=0;n<PREP_REPEATS;++n){start=ticks();const int ok=ts_design(&c,(ts_mode)m,(ts_algorithm)a,target,e?extreme:center,fs,17.9,&info);unsigned dt=ticks()-start;
            if(!ok){ts_bench_results[index]=result;return 1;}record(&result.preparation,dt,n);}
        result.rounded_peak_db=20*log10(info.rounded_peak);ts_history_reset(&h);
        for(unsigned n=0;n<BLOCKS;++n){memcpy(block,input,sizeof(block));start=ticks();ts_process_fixed(&c,&h,block,FRAMES);unsigned dt=ticks()-start;record(&result.steady,dt,n);ts_bench_sink=block[n%FRAMES];}
        ts_init(&state);if(!ts_design(&off,TS_NONE,TS_SOS,center,center,fs,17.9,0))return 1;
        for(unsigned n=0;n<64;++n){if(n%16==0)ts_request(&state,n%32?&off:&c);memcpy(block,input,sizeof(block));start=ticks();ts_begin_block(&state);ts_process(&state,block,FRAMES);unsigned dt=ticks()-start;if(dt>result.transition_max)result.transition_max=dt;ts_bench_sink=block[n%FRAMES];}
        result.ok=1;ts_bench_results[index++]=result;
#ifndef TS_TARGET_SHARC
        printf("mode=%d alg=%d extreme=%d prepare mean/max %.1f/%u, block mean/max %.2f/%u, transition max %u (clock ticks)\n",m,a,e,result.preparation.mean,result.preparation.max,result.steady.mean,result.steady.max,result.transition_max);
#endif
    }
    ts_gain_state gain;ts_gain_init(&gain);ts_gain_request(&gain,3.9810717f);
    for(unsigned n=0;n<16;++n){memcpy(block,input,sizeof(block));start=ticks();ts_gain_process(&gain,block,FRAMES);unsigned dt=ticks()-start;if(dt>ts_bench_gain_max)ts_bench_gain_max=dt;ts_bench_sink=block[n%FRAMES];}
    ts_bench_done=index;
#ifndef TS_TARGET_SHARC
    printf("timer ticks/s=%u overhead=%u gain block max=%u; host sizeof config=%zu instance=%zu; double mantissa=%d\n",(unsigned)TICKS_PER_SECOND,ts_bench_timer_overhead,ts_bench_gain_max,sizeof(ts_config),sizeof(ts_instance),DBL_MANT_DIG);
#else
    /* Halt in debugger after done; no audio/interrupts/firmware initialized. */
    for(;;){}
#endif
    return 0;
}
