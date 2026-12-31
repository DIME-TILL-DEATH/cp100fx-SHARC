/* Standalone ADSP-21489 cycle qualification. Not part of CCES production,
 * DSP framework or the effect archive. Link only the selected real module.
 * No interrupt/DMA/codec/PLL configuration performed here.
 */
#include <limits.h>
#include <stdint.h>
#include <string.h>
#ifndef SPRING_BENCH_HYBRID
#error Define SPRING_BENCH_HYBRID=0 or =1 for this standalone benchmark only
#endif
#if SPRING_BENCH_HYBRID != 0 && SPRING_BENCH_HYBRID != 1
#error Invalid benchmark algorithm
#endif
#if SPRING_BENCH_HYBRID
#include "experiments/spring/ir/prepared/test_banks.h"
typedef fx_reverb_spring_hybrid bench_instance;
#define F(x) fx_reverb_spring_hybrid_##x
#else
#include "fx_reverb_spring_parametric.h"
typedef fx_reverb_spring_parametric bench_instance;
#define F(x) fx_reverb_spring_parametric_##x
#endif
#ifdef SPRING_BENCH_HOST
/* Optional host smoke test only, not a CCLK measurement. */
#include <time.h>
#include <stdio.h>
static inline uint32_t timestamp(void){return (uint32_t)clock();}
#else
#include <Cdef21489.h>
#include <def21489.h>
#include <sysreg.h>
static inline uint32_t timestamp(void){return (uint32_t)__builtin_emuclk();}
#endif

enum {BENCH_FRAMES=32,BENCH_ROWS=12,BENCH_WARM=256,
      BENCH_DENSE=4096,BENCH_SILENCE=1024,BENCH_TAIL_LIMIT=20000};
enum {BENCH_PARAMETRIC=0,BENCH_SYNTHETIC=1,BENCH_FISHER=2,BENCH_ROLAND=3};
typedef struct {
    uint32_t blocks,min_ticks,max_ticks,mean_ticks,over_reference_budget;
    uint32_t sum_low,sum_high;
} bench_stats;
typedef struct {
    uint32_t enabled,excited,forced,quiet,released,controls_settled;
    float send,wet,dry;
} bench_tail_snapshot;
typedef struct {
    uint32_t block_index,ticks; /* first maximum, zero-based within release */
    bench_tail_snapshot before_state,after_state;
} bench_release_peak;
typedef struct {
    uint32_t source,taps,channels;
    uint32_t enable_ticks,decay_set_ticks,tail_retired,nonfinite,clips;
    float peak,checksum;
    bench_stats dense,silence,release,bypass;
    bench_release_peak release_peak;
} bench_row;
typedef struct {
    int32_t status; /* 1 running, 2 complete, negative failure */
    uint32_t version,hybrid,clock_kind,clock_hz,reference_budget,pmctl,mode1;
    uint32_t char_bits,state_words,coefficient_words,rows;
    bench_stats empty_timer;
    bench_row row[BENCH_ROWS];
} bench_report;

/* Retained debugger results and exactly one effect instance. Check MAP for
 * internal SRAM placement, including the input and coefficient arrays. */
volatile bench_report spring_bench_report;
static bench_instance state;
static float l[BENCH_FRAMES],r[BENCH_FRAMES];
#if SPRING_BENCH_HYBRID
static float synthetic[2048];
#endif
static uint32_t rng;
static inline void record(bench_stats *s,uint32_t dt)
{
    if(!s->blocks||dt<s->min_ticks)s->min_ticks=dt;
    if(dt>s->max_ticks)s->max_ticks=dt;
    uint32_t prev=s->sum_low;s->sum_low+=dt;
    if(s->sum_low<prev)++s->sum_high;
    ++s->blocks;
#ifndef SPRING_BENCH_HOST
    if(dt>=262144u)++s->over_reference_budget;
#endif
}
static void finish(bench_stats *s)
{
    /* Outside timing interval; exact 64-bit sum stored as two 32-bit words.
     * Mean is rounded using floating arithmetic, not used as WCET. */
    if(s->blocks)s->mean_ticks=(uint32_t)
        (((double)s->sum_high*4294967296.0+s->sum_low)/s->blocks+0.5);
}
static void fill(unsigned excite)
{
    for(unsigned i=0;i<BENCH_FRAMES;i++){
        rng=1664525u*rng+1013904223u;
        l[i]=excite?((int)(rng>>16)-32768)*(1.f/1048576.f):0.f;
        r[i]=0.f;
    }
}
static int bench_settled(float x,float target)
{
    union {float value;uint32_t bits;} a,b;
    a.value=x;b.value=fx_approach(x,target);
    return a.bits==b.bits;
}
static bench_tail_snapshot capture_tail(void)
{
    const fx_tail *q=&state.tail;
    const fx_spring_controls *a=&state.live,*t=&state.target;
    bench_tail_snapshot snap={0};
    snap.enabled=q->enabled;snap.excited=q->excited;snap.forced=q->forced;
    snap.quiet=q->quiet;snap.released=state.released;
    snap.send=q->send;snap.wet=q->wet;snap.dry=q->dry;
    snap.controls_settled=bench_settled(a->mix,t->mix)&&bench_settled(a->dwell,t->dwell)&&
        bench_settled(a->tone,t->tone)&&bench_settled(a->drip,t->drip)&&bench_settled(a->tail,t->tail);
    return snap;
}
static int block(bench_row *row,bench_stats *stats,unsigned excite)
{
    fill(excite);
    int was_active=F(active)(&state);
    int track_release=stats==&row->release;
    bench_tail_snapshot before_state={0};
    if(track_release)before_state=capture_tail();
    uint32_t start=timestamp();
    int rc;
    if(row->channels==1)rc=F(process_mono)(&state,l,BENCH_FRAMES);
    else rc=F(process)(&state,(fx_block){l,r,BENCH_FRAMES});
    uint32_t elapsed=timestamp()-start;
    /* Capture outside the measured process interval, before record updates max. */
    if(track_release&&(!stats->blocks||elapsed>stats->max_ticks)){
        row->release_peak.block_index=stats->blocks;
        row->release_peak.ticks=elapsed;
        row->release_peak.before_state=before_state;
        row->release_peak.after_state=capture_tail();
    }
    if(stats)record(stats,elapsed);
    if(rc!=(was_active?1:0))return 0;
    for(unsigned i=0;i<BENCH_FRAMES;i++){
        if(!fx_float_isfinite(l[i])||!fx_float_isfinite(r[i])){++row->nonfinite;return 0;}
        float peak=fmaxf(fabsf(l[i]),fabsf(r[i]));
        if(peak>row->peak)row->peak=peak;
        if(fabsf(l[i])>=1.f)++row->clips;
        if(row->channels==2&&fabsf(r[i])>=1.f)++row->clips;
    }
    row->checksum+=l[0]+r[0];
    return 1;
}
static int run_case(unsigned source,unsigned taps,unsigned channels)
{
    bench_row row={0};row.source=source;row.taps=taps;row.channels=channels;
    if(spring_bench_report.rows>=BENCH_ROWS)return 0;
    F(init)(&state);rng=123u;
#if SPRING_BENCH_HYBRID
    const float *ir=source==BENCH_FISHER?fisher_k10_ir:
        source==BENCH_ROLAND?roland_re301_ir:synthetic;
    if(!F(bind_ir)(&state,FX_SPRING_TANK,ir,taps))return 0;
#endif
    if(!F(set)(&state,FX_SPRING_MIX,32)||!F(set)(&state,FX_SPRING_DWELL,64)
       ||!F(set)(&state,FX_SPRING_TONE,100)||!F(set)(&state,FX_SPRING_DRIP,16)
       ||!F(set)(&state,FX_SPRING_TAIL_LEVEL,127)
       ||!F(set)(&state,FX_SPRING_DECAY,127))return 0;
    uint32_t start=timestamp();int ok=F(set)(&state,FX_ENABLE,1);
    row.enable_ticks=timestamp()-start;if(!ok)return 0;
    for(unsigned i=0;i<BENCH_WARM;i++)if(!block(&row,0,1))return 0;
    for(unsigned i=0;i<BENCH_DENSE;i++)if(!block(&row,&row.dense,1))return 0;
    /* Measure control update separately from audio. Restore max decay
     * before measuring silence and release; no live reset. */
    start=timestamp();ok=F(set)(&state,FX_SPRING_DECAY,75);
    row.decay_set_ticks=timestamp()-start;
    if(!ok||!F(set)(&state,FX_SPRING_DECAY,127))return 0;
    for(unsigned i=0;i<BENCH_SILENCE;i++)if(!block(&row,&row.silence,0))return 0;
    for(unsigned i=0;i<BENCH_WARM;i++)if(!block(&row,0,1))return 0;
    if(!F(set)(&state,FX_ENABLE,0))return 0;
    for(unsigned i=0;i<BENCH_TAIL_LIMIT&&F(active)(&state);i++)
        if(!block(&row,&row.release,0))return 0;
    row.tail_retired=!F(active)(&state);
    if(!row.tail_retired||!row.release.blocks||row.release_peak.block_index>=row.release.blocks||
       row.release_peak.ticks!=row.release.max_ticks)return 0;
    for(unsigned i=0;i<256u;i++)if(!block(&row,&row.bypass,1))return 0;
    finish(&row.dense);finish(&row.silence);finish(&row.release);finish(&row.bypass);
    spring_bench_report.row[spring_bench_report.rows]=row;
    ++spring_bench_report.rows;
#ifdef SPRING_BENCH_HOST
    printf("source=%u taps=%u ch=%u state_words=%u dense_max=%u release_blocks=%u peak=%g clips=%u\n",
        source,taps,channels,(unsigned)spring_bench_report.state_words,
        (unsigned)row.dense.max_ticks,(unsigned)row.release.blocks,(double)row.peak,(unsigned)row.clips);
#endif
    return 1;
}

int main(void)
{
    spring_bench_report.status=1;
    spring_bench_report.version=2;
    spring_bench_report.hybrid=SPRING_BENCH_HYBRID;
    spring_bench_report.char_bits=CHAR_BIT;
    spring_bench_report.state_words=(uint32_t)((sizeof state*CHAR_BIT+31u)/32u);
#ifdef SPRING_BENCH_HOST
    spring_bench_report.clock_kind=0;
    spring_bench_report.clock_hz=CLOCKS_PER_SEC;
#else
    spring_bench_report.clock_kind=1;
    spring_bench_report.clock_hz=0; /* obtain actual CCLK from debugger/board */
    spring_bench_report.reference_budget=262144u; /* production DEV_BOARD comparison */
    spring_bench_report.pmctl=*pPMCTL;
    spring_bench_report.mode1=(uint32_t)sysreg_read(sysreg_MODE1);
#endif
    bench_stats empty={0};
    for(unsigned i=0;i<256u;i++){
        uint32_t start=timestamp(),stop=timestamp();
        record(&empty,stop-start);
    }
    finish(&empty);spring_bench_report.empty_timer=empty;
#if SPRING_BENCH_HYBRID
    spring_bench_report.coefficient_words=2048u+FISHER_K10_IR_TAPS+ROLAND_RE301_IR_TAPS;
    for(unsigned i=0;i<2048u;i++)synthetic[i]=.01f/(float)(i+1u);
    const unsigned ns[]={1,1024,1536,2048};
    for(unsigned channels=1;channels<=2;channels++){
        for(unsigned j=0;j<4;j++)if(!run_case(BENCH_SYNTHETIC,ns[j],channels))goto fail;
        if(!run_case(BENCH_FISHER,FISHER_K10_IR_TAPS,channels))goto fail;
        if(!run_case(BENCH_ROLAND,ROLAND_RE301_IR_TAPS,channels))goto fail;
    }
#else
    for(unsigned channels=1;channels<=2;channels++)
        if(!run_case(BENCH_PARAMETRIC,0,channels))goto fail;
#endif
    spring_bench_report.status=2;
    goto done;
fail:
    spring_bench_report.status=-1;
done:
#ifdef SPRING_BENCH_HOST
    return spring_bench_report.status==2?0:1;
#else
    /* No DMA/interrupts started. Halt after status=2 to read report. */
    for(;;){}
#endif
}
