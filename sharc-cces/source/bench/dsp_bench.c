#include "../config.h"
#include "dsp_bench.h"
#include "fira_bench.h"

#if CP100FX_DSP_BENCH
#include "../dsp/dsp_chain.h"
#include "../memory/fx_pool.h"
#include "spatial_bench.h"
#include "../memory/spatial_memory.h"
#include "../modules/eq/eq.h"
#include "../modules/master_eq/master_eq.h"
#include "../modules/chorus/chorus.h"
#include "../modules/flanger/flanger.h"
#include "../modules/phaser/phaser.h"
#include "../modules/tremolo/tremolo.h"
#include "../modules/resonance_filter/resonance_filter.h"
#include "../modules/gate/gate.h"
#include "../modules/compressor/compressor.h"
#include "../modules/early_reflections/early_reflections.h"
#include <float.h>
#include <stddef.h>
#include <string.h>

#if CP100FX_AUDIO_BLOCK_FRAMES != 32
#error DSP Bench requires 32-frame blocks
#endif
#define FRAMES CP100FX_AUDIO_BLOCK_FRAMES
#define WORDS(s) ((unsigned int)((s) / sizeof(uint32_t)))
typedef char bench_row_layout[(sizeof(dsp_bench_row_t)==108u*sizeof(uint32_t))?1:-1];
typedef char bench_header_layout[(offsetof(dsp_bench_report_t,rows)==17u*sizeof(uint32_t))?1:-1];
typedef union {float f; uint32_t u;} word_float_t;
typedef struct {unsigned int module, variant; const cp100fx_dsp_ops_t *ops;} bench_case_t;
#define PAIR(id,name,v) {id,v,&cp100fx_##name##_mono},{id,v,&cp100fx_##name##_stereo}
#define MONO(id,name,v) {id,v,&cp100fx_##name##_mono}
#define STEREO(id,name,v) {id,v,&cp100fx_##name##_stereo}

/* Stable case order. RF stereo and Master EQ are measured for research,
 * not admitted as menu entries in A2-Full. */
static const bench_case_t cases[] = {
#if CP100FX_DSP_BENCH_EQ
    PAIR(DSP_BENCH_EQ,eq,0), PAIR(DSP_BENCH_MASTER_EQ,master_eq,0),
#if CP100FX_EQ_ASM_PROBE
    PAIR(DSP_BENCH_EQ,eq_asm_probe,1), PAIR(DSP_BENCH_MASTER_EQ,master_eq_asm_probe,1),
    STEREO(DSP_BENCH_EQ,eq_asm_direct,2), STEREO(DSP_BENCH_MASTER_EQ,master_eq_asm_direct,2),
#endif
#endif
    PAIR(DSP_BENCH_CHORUS,chorus,0), PAIR(DSP_BENCH_CHORUS,chorus,1),
    PAIR(DSP_BENCH_CHORUS,chorus,2), PAIR(DSP_BENCH_CHORUS,chorus,3),
    PAIR(DSP_BENCH_CHORUS,chorus,4), PAIR(DSP_BENCH_CHORUS,chorus,5),
#if CP100FX_CHORUS_TRIPLE_PROBE
    PAIR(DSP_BENCH_CHORUS,chorus_probe,6), PAIR(DSP_BENCH_CHORUS,chorus_probe,7),
    PAIR(DSP_BENCH_CHORUS,chorus_block,8), PAIR(DSP_BENCH_CHORUS,chorus_block,9),
#endif
    PAIR(DSP_BENCH_FLANGER,flanger,0), PAIR(DSP_BENCH_FLANGER,flanger,1),
    PAIR(DSP_BENCH_PHASER,phaser,0), PAIR(DSP_BENCH_PHASER,phaser,1),
    PAIR(DSP_BENCH_PHASER,phaser,2), PAIR(DSP_BENCH_PHASER,phaser,3),
    PAIR(DSP_BENCH_PHASER,phaser,4),
#if CP100FX_MOD_SHARED_PROBE
    STEREO(DSP_BENCH_FLANGER,flanger_shared,2), STEREO(DSP_BENCH_FLANGER,flanger_shared,3),
    STEREO(DSP_BENCH_PHASER,phaser_shared,5), STEREO(DSP_BENCH_PHASER,phaser_shared,6),
    STEREO(DSP_BENCH_PHASER,phaser_shared,7), STEREO(DSP_BENCH_PHASER,phaser_shared,8),
    STEREO(DSP_BENCH_PHASER,phaser_shared,9),
#endif
    PAIR(DSP_BENCH_TREMOLO,tremolo,0), PAIR(DSP_BENCH_TREMOLO,tremolo,1),
    PAIR(DSP_BENCH_TREMOLO,tremolo,2), STEREO(DSP_BENCH_TREMOLO,tremolo,3),
    STEREO(DSP_BENCH_TREMOLO,tremolo,4), STEREO(DSP_BENCH_TREMOLO,tremolo,5),
#if CP100FX_TREMOLO_SINE_PROBE
    PAIR(DSP_BENCH_TREMOLO,tremolo_sine_probe,6), STEREO(DSP_BENCH_TREMOLO,tremolo_sine_probe,9),
#endif
#if CP100FX_TREMOLO_CONTROL_PROBE
    PAIR(DSP_BENCH_TREMOLO,tremolo_control,12), PAIR(DSP_BENCH_TREMOLO,tremolo_control,14),
    STEREO(DSP_BENCH_TREMOLO,tremolo_control,15), STEREO(DSP_BENCH_TREMOLO,tremolo_control,17),
#endif
    PAIR(DSP_BENCH_RF,resonance_filter,0), PAIR(DSP_BENCH_RF,resonance_filter,1),
    PAIR(DSP_BENCH_RF,resonance_filter,2), PAIR(DSP_BENCH_RF,resonance_filter,3),
    PAIR(DSP_BENCH_RF,resonance_filter,4), PAIR(DSP_BENCH_RF,resonance_filter,5),
    PAIR(DSP_BENCH_RF,resonance_filter,6), PAIR(DSP_BENCH_RF,resonance_filter,7),
    PAIR(DSP_BENCH_RF,resonance_filter,8),
    {DSP_BENCH_GATE,0,&cp100fx_gate},
    PAIR(DSP_BENCH_COMPRESSOR,compressor,0),
    STEREO(DSP_BENCH_ER,early_reflections,0),
    STEREO(DSP_BENCH_ER,early_reflections,1),
    STEREO(DSP_BENCH_ER,early_reflections,2),
    STEREO(DSP_BENCH_DELAY,bench_delay,0),
    STEREO(DSP_BENCH_DELAY,bench_delay,1),
#if CP100FX_DSP_BENCH_REVERB
    STEREO(DSP_BENCH_RV_CLASSIC,bench_reverb_classic,0),
    STEREO(DSP_BENCH_RV_CLASSIC,bench_reverb_classic,8),
    STEREO(DSP_BENCH_RV_SPATIAL,bench_reverb_spatial,1),
    STEREO(DSP_BENCH_RV_SPATIAL,bench_reverb_spatial,2),
    STEREO(DSP_BENCH_RV_SPATIAL,bench_reverb_spatial,3),
    STEREO(DSP_BENCH_RV_SPATIAL,bench_reverb_spatial,9),
    STEREO(DSP_BENCH_RV_SPATIAL,bench_reverb_spatial,10),
    STEREO(DSP_BENCH_RV_SPATIAL,bench_reverb_spatial,11),
    STEREO(DSP_BENCH_RV_LEGACY_SPRING,bench_reverb_legacy_spring,4),
    STEREO(DSP_BENCH_RV_LEGACY_SPRING,bench_reverb_legacy_spring,12),
    STEREO(DSP_BENCH_RV_NONLINEAR,bench_reverb_nonlinear,5),
    STEREO(DSP_BENCH_RV_NONLINEAR,bench_reverb_nonlinear,6),
    STEREO(DSP_BENCH_RV_NONLINEAR,bench_reverb_nonlinear,13),
    STEREO(DSP_BENCH_RV_NONLINEAR,bench_reverb_nonlinear,14),
    PAIR(DSP_BENCH_SPRING_PARAMETRIC,bench_spring_parametric,0),
    PAIR(DSP_BENCH_SPRING_HYBRID_CPU,bench_spring_hybrid,1),
    PAIR(DSP_BENCH_SPRING_HYBRID_CPU,bench_spring_hybrid,1024),
    PAIR(DSP_BENCH_SPRING_HYBRID_CPU,bench_spring_hybrid,1536),
    PAIR(DSP_BENCH_SPRING_HYBRID_CPU,bench_spring_hybrid,2048),
#endif
};
#undef PAIR
#undef MONO
#undef STEREO
#define CASE_COUNT (sizeof cases/sizeof cases[0])
typedef char bench_capacity[(CASE_COUNT+2u<=DSP_BENCH_CAPACITY)?1:-1];

volatile dsp_bench_report_t *g_dsp_bench_report;
volatile unsigned int g_dsp_bench_status, g_dsp_bench_words;
volatile unsigned int g_tremolo_saw_probe_status,g_tremolo_saw_probe_points;
volatile float g_tremolo_saw_probe_max_abs,g_tremolo_saw_probe_max_rel;
volatile unsigned g_tremolo_sine_probe_status,g_tremolo_sine_probe_points;
volatile float g_tremolo_sine_probe_max_abs;
volatile unsigned g_tremolo_control_probe_status,g_tremolo_control_probe_points,g_tremolo_control_probe_segments;
volatile float g_tremolo_control_probe_max_abs;
volatile unsigned *g_biquad_probe_report;
volatile unsigned g_biquad_probe_status,g_biquad_probe_words;

#ifdef CP100FX_DSP_BENCH_HOST
/* Deterministic fake counter validates the harness only; never CPU timing. */
static unsigned int fake_clock;
static unsigned int ticks(void) {return ++fake_clock;}
static unsigned int mode1(void) {return 0u;}
static dsp_bench_report_t host_report;
static float host_er_rings[CP100FX_ER_EXTERNAL_WORDS];
static float host_spatial_rings[2][225280u+16384u];
#else
#include <Cdef21489.h>
#include <def21489.h>
#include <sysreg.h>
#if CP100FX_EQ_ASM_PROBE
#include <filter.h>
#endif
#include "../memory/sdram_pool.h"
#include "../modules/nam/nam.h"
#include "../modules/nam/pipeline/nam_pipeline_loader.h"
#include "../modules/nam/pipeline/nam_profile_image.h"
#include "../modules/ir/ir.h"
static unsigned int ticks(void) {return (unsigned int)__builtin_emuclk();}
static unsigned int mode1(void) {return (unsigned int)sysreg_read(sysreg_MODE1);}
extern void nam_reset_c(void);

/* Same synthetic N2P1 image as the existing comparison fixture. */
static unsigned long bench_weight(unsigned long i)
{
	return i % 7 < 4 ? 0x3c000000ul : 0xbc800000ul;
}

static void bench_expand_nam(unsigned long dm *image)
{
	unsigned long i, j, row, pos = 9 + 568;
	for (i = 0; i < NAM_N2P1_WORDS; ++i)
		image[i] = 0;
	for (i = 0; i < sizeof(profile_metadata) / sizeof(profile_metadata[0]); ++i)
		image[profile_metadata[i].offset] = profile_metadata[i].word;
	for (i = 0; i < 23; ++i) {
		unsigned long pre = 9 + 11 + 24 * i + 8;
		for (j = pre; j < pre + 16; ++j)
			image[j] = bench_weight(j);
	}
	/* Rechannel and head, then four convolution rows and residuals.
	 * Leave each guard pair zero. Loader verifies the fixed CRC. */
	for (i = 0; i < 24; ++i) {
		unsigned long count = image[pos + 1];
		pos += 2;
		row = i ? 2 * image[9 + 11 + 24 * (i - 1) + 5] + 2 : 0;
		for (j = 0; j < count; ++j) {
			if (!i ? j < 136 : (j < 4 * row ? j % row < row - 2 : j < 4 * row + 72))
				image[pos + j] = bench_weight(pos + j);
		}
		pos += count;
	}
}

static int prepare_nam(cp100fx_nam_context_t *ctx, dsp_bench_row_t *row)
{
    unsigned long dm *image = nam_pipeline_staging();
    unsigned int before;
    if (!image || !nam_acquire_model(ctx)) return 0;
    bench_expand_nam(image);
    row->fixture_crc = image[6];
    if (nam_pipeline_load(image,NAM_N2P1_WORDS)) return 0;
    before=mode1();
    nam_reset_c();
    if (before!=mode1()) {row->flags|=DSP_BENCH_ERR_MODE1;return 0;}
    nam_publish_model(ctx,1,row->fixture_crc);
    return 1;
}
static int prepare_ir(cp100fx_ir_context_t *ctx)
{
    float taps[32];
    unsigned int base,i,ticket=ir_stage_begin(ctx);
    if (!ticket) return 0;
    for (base=0u;base<IR_TAPS;base+=32u) {
        for(i=0u;i<32u;++i) {
            unsigned int n=base+i;
            taps[i]=n==0u?.5f:n==127u?.25f:n==IR_TAPS-1u?.125f:0.f;
        }
        if(!ir_stage_write(ctx,ticket,taps,32u)) return 0;
    }
    return ir_stage_finish(ctx,ticket)&&ir_stage_activate(ctx,ticket);
}
#endif

static unsigned int bits(float f)
{word_float_t v;v.f=f;return v.u;}
static float from_bits(unsigned int u)
{word_float_t v;v.u=u;return v.f;}
static unsigned int xorshift(unsigned int x)
{x^=x<<13;x^=x>>17;x^=x<<5;return x;}
static float sample(unsigned int n)
{return ((int)(xorshift(n+1u)&65535u)-32768)*(1.f/524288.f);}

static int param(const bench_case_t *c,void *ctx,unsigned int p,unsigned int v)
{return c->ops->set_parameter(ctx,p,v);}
#define LOCAL(p,v) param(c,ctx,CP100FX_DSP_PARAM_FX_BASE+(p),(v))
static int configure(const bench_case_t *c,void *ctx)
{
    unsigned int v=c->variant,i;
    switch(c->module){
    case DSP_BENCH_EQ:
        for(i=0u;i<5u;++i)if(!LOCAL(i,i&1u?12u:18u))return 0;
        return LOCAL(5u,20u)&&LOCAL(6u,20u);
    case DSP_BENCH_MASTER_EQ:
        return LOCAL(0u,20u)&&LOCAL(1u,28u)&&LOCAL(2u,20u)&&
            param(c,ctx,CP100FX_DSP_PARAM_FX_FREQUENCY_HZ,1000u);
    case DSP_BENCH_CHORUS:
        return LOCAL(4u,v>=8u?v-6u:v>=6u?v-4u:v)&&LOCAL(0u,64u)&&LOCAL(1u,96u)&&LOCAL(2u,64u)&&LOCAL(3u,64u)&&LOCAL(5u,20u);
    case DSP_BENCH_FLANGER:
        return LOCAL(0u,64u)&&LOCAL(1u,v%2u)&&LOCAL(2u,96u)&&LOCAL(3u,64u)&&LOCAL(4u,64u)&&LOCAL(5u,64u)&&LOCAL(6u,20u);
    case DSP_BENCH_PHASER:
        return LOCAL(0u,64u)&&LOCAL(1u,96u)&&LOCAL(2u,64u)&&LOCAL(3u,64u)&&LOCAL(4u,64u)&&LOCAL(5u,v%5u)&&LOCAL(6u,20u);
    case DSP_BENCH_TREMOLO:
        v%=6u;
        return LOCAL(0u,96u)&&LOCAL(1u,96u)&&LOCAL(2u,64u)&&LOCAL(3u,v>=3u)&&LOCAL(6u,v%3u);
    case DSP_BENCH_RF:
        return LOCAL(0u,64u)&&LOCAL(1u,v%3u)&&LOCAL(2u,v<7u?0u:v-6u)&&
            LOCAL(3u,96u)&&LOCAL(4u,32u)&&LOCAL(5u,32u)&&LOCAL(6u,32u)&&
            LOCAL(7u,32u)&&LOCAL(10u,32u)&&LOCAL(11u,64u)&&LOCAL(12u,v<7u?v:0u);
    case DSP_BENCH_ER:
        return LOCAL(0u,96u)&&LOCAL(1u,v==0u?0u:v==1u?48u:127u)&&
            param(c,ctx,CP100FX_DSP_PARAM_FX_TAILS,v!=0u);
    case DSP_BENCH_DELAY:
        return LOCAL(0u,96u)&&LOCAL(1u,70u)&&LOCAL(5u,32u)&&LOCAL(7u,48u)&&LOCAL(8u,48u)&&LOCAL(9u,64u)&&
            LOCAL(10u,v)&&param(c,ctx,CP100FX_DSP_PARAM_FX_TIME_MS,40u);
#if CP100FX_DSP_BENCH_REVERB
    case DSP_BENCH_RV_CLASSIC: case DSP_BENCH_RV_SPATIAL:
    case DSP_BENCH_RV_NONLINEAR: case DSP_BENCH_RV_LEGACY_SPRING:
        return LOCAL(1u,v&7u)&&LOCAL(0u,96u)&&LOCAL(3u,55u)&&LOCAL(2u,70u);
    case DSP_BENCH_SPRING_PARAMETRIC: case DSP_BENCH_SPRING_HYBRID_CPU:
        return LOCAL(0u,32u)&&LOCAL(2u,75u)&&LOCAL(3u,64u)&&LOCAL(4u,100u)&&LOCAL(5u,32u)&&LOCAL(6u,127u);
#endif
    case DSP_BENCH_COMPRESSOR:
        return LOCAL(0u,32u)&&LOCAL(1u,64u)&&LOCAL(2u,0u)&&LOCAL(3u,10u)&&LOCAL(4u,32u);
    case DSP_BENCH_GATE:
        return param(c,ctx,CP100FX_DSP_PARAM_THRESHOLD,64u)&&
            param(c,ctx,CP100FX_DSP_PARAM_ATTACK,0u)&&param(c,ctx,CP100FX_DSP_PARAM_DECAY,8u);
    case DSP_BENCH_NAM: case DSP_BENCH_IR: return 1;
    default: return 0;
    }
}
static int change(const bench_case_t *c,void *ctx,unsigned int n)
{
    unsigned int odd=n&1u;
    switch(c->module){
    case DSP_BENCH_EQ:return LOCAL(0u,odd?18u:12u);
    case DSP_BENCH_MASTER_EQ:return LOCAL(1u,odd?28u:20u);
    case DSP_BENCH_CHORUS:return LOCAL(1u,odd?96u:80u);
    case DSP_BENCH_FLANGER:return LOCAL(3u,odd?64u:48u);
    case DSP_BENCH_PHASER:return LOCAL(2u,odd?64u:48u);
    case DSP_BENCH_TREMOLO:return LOCAL(2u,odd?64u:48u);
    case DSP_BENCH_RF:return LOCAL(6u,odd?32u:24u);
    case DSP_BENCH_ER:
        if(c->variant==1u&&n==0u)return LOCAL(1u,96u);
        return LOCAL(0u,odd?96u:80u);
    case DSP_BENCH_DELAY:
        if(n==0u)return param(c,ctx,CP100FX_DSP_PARAM_FX_TIME_MS,65u);
        return LOCAL(1u,odd?70u:64u);
#if CP100FX_DSP_BENCH_REVERB
    case DSP_BENCH_RV_CLASSIC: case DSP_BENCH_RV_SPATIAL:
    case DSP_BENCH_RV_NONLINEAR: case DSP_BENCH_RV_LEGACY_SPRING:
        if(c->variant>=8u&&n==0u)return LOCAL(9u,17u);
        return LOCAL(0u,odd?96u:80u);
    case DSP_BENCH_SPRING_PARAMETRIC: case DSP_BENCH_SPRING_HYBRID_CPU:
        return LOCAL(0u,odd?32u:24u);
#endif
    case DSP_BENCH_COMPRESSOR:return LOCAL(1u,odd?64u:32u);
    case DSP_BENCH_GATE:return param(c,ctx,CP100FX_DSP_PARAM_DECAY,odd?8u:12u);
    case DSP_BENCH_NAM:return param(c,ctx,CP100FX_DSP_PARAM_MONITOR,odd?0u:1u);
    case DSP_BENCH_IR:return param(c,ctx,CP100FX_DSP_PARAM_PAN,odd?63u:32u);
    default:return 0;
    }
}
#undef LOCAL

static void record_ticks(dsp_bench_phase_t *s,unsigned int dt,unsigned int budget)
{
    uint32_t old=s->sum_low;
    s->sum_low+=dt;
    if(s->sum_low<old)++s->sum_high;
    if(!s->blocks||dt<s->min_ticks)s->min_ticks=dt;
    if(!s->blocks||dt>s->max_ticks){s->max_ticks=dt;s->max_at=s->blocks;}
    if(budget&&dt>=budget)++s->over_budget;
    ++s->blocks;
}
static void record_sample(dsp_bench_phase_t *s,float x)
{
    float a;
    s->hash=(s->hash^bits(x))*16777619u;
    if(!(x>=-FLT_MAX&&x<=FLT_MAX)){++s->nonfinite;return;}
    a=x<0.f?-x:x;
    if(a>from_bits(s->peak_bits))s->peak_bits=bits(a);
    if(a>1.f)++s->clips;
}
static const unsigned int phase_blocks[DSP_BENCH_PHASES]={256u,1024u,256u,32u,16u,128u};
/* Match the production chain's even-word alignment for the paired NAM kernel. */
#pragma align _LONG
static float bench_left[FRAMES];
#pragma align _LONG
static float bench_right[FRAMES];

static int spatial_case(const bench_case_t *c){return c->module>=DSP_BENCH_DELAY;}
static int natural_spring(const bench_case_t *c)
{return c->ops->channels==CP100FX_DSP_STEREO&&
    (c->module==DSP_BENCH_SPRING_PARAMETRIC||
     (c->module==DSP_BENCH_SPRING_HYBRID_CPU&&c->variant==1536u));}

static int run_phases(const bench_case_t *c,void *ctx,dsp_bench_row_t *row,unsigned int budget)
{
    const cp100fx_dsp_ops_t *ops=c->ops;
    unsigned int p,n,i,seq=0u,prior=0u,have_prior=0u,begin,dt,before;
    float *left=bench_left,*right=bench_right;
    cp100fx_dsp_block_t b={left,ops->channels==CP100FX_DSP_MONO?0:right,FRAMES};
    for(p=0u;p<DSP_BENCH_PHASES;++p){
        dsp_bench_phase_t *s=&row->phase[p];
        s->hash=2166136261u;
        unsigned int blocks=(c->module==DSP_BENCH_ER&&c->variant==2u&&p==DSP_BENCH_RELEASE)?8192u:
            (natural_spring(c)&&p==DSP_BENCH_RELEASE)?20000u:phase_blocks[p];
        if(p==DSP_BENCH_WARM||p==DSP_BENCH_RELEASE){
            int ok=1;
            begin=ticks();
            if(p==DSP_BENCH_RELEASE&&((c->module==DSP_BENCH_ER&&c->variant==1u)||
                (spatial_case(c)&&!natural_spring(c))))
                ok=param(c,ctx,CP100FX_DSP_PARAM_FX_TAILS,0u);
            ok=ok&&param(c,ctx,CP100FX_DSP_PARAM_ENABLE,p==DSP_BENCH_WARM);dt=ticks()-begin;
            if(p==DSP_BENCH_WARM)row->enable_ticks=dt;else row->disable_ticks=dt;
            if(!ok){row->flags|=DSP_BENCH_ERR_PARAM;return 0;}
        }
        for(n=0u;n<blocks;++n,++seq){
            int result=0,called=0;
            if(p==DSP_BENCH_CHANGE){
                int ok;
                begin=ticks();ok=change(c,ctx,n);dt=ticks()-begin;
                if(dt>s->setter_max_ticks)s->setter_max_ticks=dt;
                if(!ok){row->flags|=DSP_BENCH_ERR_PARAM;return 0;}
            }
            for(i=0u;i<FRAMES;++i){
                left[i]=(p==DSP_BENCH_SILENCE||((c->module==DSP_BENCH_ER||spatial_case(c))&&p==DSP_BENCH_RELEASE))?0.f:sample(seq*64u+i);
                right[i]=ops->channels==CP100FX_DSP_MONO_STEREO?left[i]:
                    (p==DSP_BENCH_SILENCE||((c->module==DSP_BENCH_ER||spatial_case(c))&&p==DSP_BENCH_RELEASE))?0.f:sample(seq*64u+i+32u);
            }
#ifndef CP100FX_DSP_BENCH_HOST
            /* Real FIRA is asynchronous. Let one nominal hardware period
             * elapse between calls, outside the measured CPU interval. */
            if(c->module==DSP_BENCH_IR&&have_prior){
                if(ticks()-prior>=budget)++s->late_pace;
                else while(ticks()-prior<budget){}
            }
#else
            (void)prior;(void)have_prior;
#endif
            before=mode1();
            begin=ticks();
            if(ops->needs_process(ctx)){
                called=1;
                if(ops->sidechain)ops->sidechain(ctx,b.left,b.right,FRAMES);
                result=ops->process(ctx,&b);
            }
            dt=ticks()-begin;
            prior=begin;have_prior=1u;
            record_ticks(s,dt,budget);
            s->calls+=(unsigned int)called;
            if(result>0)++s->changed;
            if(before!=mode1()){
                ++s->mode1_failures;row->flags|=DSP_BENCH_ERR_MODE1;return 0;
            }
            if(result<0){row->flags|=DSP_BENCH_ERR_CALLBACK;return 0;}
            for(i=0u;i<FRAMES;++i){
                record_sample(s,left[i]);
                if(b.right)record_sample(s,right[i]);
            }
            if(s->nonfinite){row->flags|=DSP_BENCH_ERR_NONFINITE;return 0;}
        }
        if(s->over_budget)row->flags|=DSP_BENCH_ERR_BUDGET;
        if(s->late_pace)row->flags|=DSP_BENCH_ERR_PACE;
        if(p==DSP_BENCH_DENSE&&s->calls!=s->blocks)row->flags|=DSP_BENCH_ERR_STATE;
        if((p==DSP_BENCH_RELEASE||p==DSP_BENCH_OFF)&&ops->needs_process(ctx))
            row->flags|=DSP_BENCH_ERR_IDLE;
#ifndef CP100FX_DSP_BENCH_HOST
        if(p==DSP_BENCH_WARM&&c->module==DSP_BENCH_NAM&&
            ((cp100fx_nam_context_t *)ctx)->state!=CP100FX_NAM_ACTIVE)row->flags|=DSP_BENCH_ERR_STATE;
        if(p==DSP_BENCH_WARM&&c->module==DSP_BENCH_IR&&
            ((cp100fx_ir_context_t *)ctx)->ir_state!=IR_ACTIVE)row->flags|=DSP_BENCH_ERR_STATE;
#endif
    }
    return row->flags==0u;
}

static void run_case(const bench_case_t *c,void *fixed)
{
    dsp_bench_row_t row={0};
    const cp100fx_dsp_ops_t *ops=c->ops;
    unsigned int begin,before=mode1();
    int ok;
    unsigned ring_words=cp100fx_spatial_bench_ring_words(c->module);
    float *coeff=0;
#ifndef CP100FX_DSP_BENCH_HOST
    cp100fx_spatial_memory_t spatial_mem={0};
#endif
    void *ctx=fixed?fixed:cp100fx_fx_pool_allocate(1u,ops->storage_size);
    row.module=c->module;row.channels=ops->channels;row.variant=c->variant;
    row.state_words=(unsigned int)((ops->storage_size+sizeof(float)-1u)/sizeof(float));
    if(!ctx){row.flags|=DSP_BENCH_ERR_SETUP;goto done;}
    if(c->module==DSP_BENCH_ER){
        float *rings;
#ifdef CP100FX_DSP_BENCH_HOST
        rings=host_er_rings;
#else
        rings=cp100fx_sdram_pool_allocate(0x4552424eu,CP100FX_ER_EXTERNAL_WORDS);
#endif
        if(!cp100fx_er_bind(ctx,rings,CP100FX_ER_EXTERNAL_WORDS)){row.flags|=DSP_BENCH_ERR_SETUP;goto done;}
        row.state_words+=CP100FX_ER_EXTERNAL_WORDS;
    }
    if(ring_words){
        unsigned two=(c->module==DSP_BENCH_DELAY?c->variant==1u:c->variant>=8u);
        float *primary,*spare=0;
#ifdef CP100FX_DSP_BENCH_HOST
        primary=host_spatial_rings[0];if(two)spare=host_spatial_rings[1];
#else
        if(!cp100fx_spatial_memory_acquire(&spatial_mem,0u,0x53504130u,ring_words)){
            row.flags|=DSP_BENCH_ERR_SETUP;goto done;
        }
        primary=spatial_mem.ring[0];
        if(two){
            if(!cp100fx_spatial_memory_acquire(&spatial_mem,1u,0x53504131u,ring_words)){
                row.flags|=DSP_BENCH_ERR_SETUP;goto done;
            }
            spare=spatial_mem.ring[1];
        }
#endif
        if(!cp100fx_spatial_bench_bind(c->module,ctx,primary,spare)){
            row.flags|=DSP_BENCH_ERR_SETUP;goto done;
        }
        row.state_words+=ring_words*(1u+two);
    }
    /* Record any MODE1 change across all setup and processing paths. */
#ifndef CP100FX_DSP_BENCH_HOST
    if(c->module==DSP_BENCH_NAM){
        begin=ticks();ok=prepare_nam(ctx,&row);row.init_ticks=ticks()-begin;
        if(!ok){row.flags|=DSP_BENCH_ERR_SETUP;goto done;}
    }else
#endif
    {
        begin=ticks();ok=ops->init(ctx);row.init_ticks=ticks()-begin;
        if(ok<=0){row.flags|=DSP_BENCH_ERR_SETUP;goto done;}
        begin=ticks();ok=ops->reset(ctx);row.reset_ticks=ticks()-begin;
        if(!ok){row.flags|=DSP_BENCH_ERR_SETUP;goto done;}
    }
#if CP100FX_DSP_BENCH_REVERB
    if(c->module==DSP_BENCH_SPRING_HYBRID_CPU){
        unsigned n=c->variant;
        coeff=cp100fx_fx_pool_allocate(2u,n*sizeof(float));
        if(!coeff){row.flags|=DSP_BENCH_ERR_SETUP;goto done;}
        row.fixture_crc=2166136261u;
        for(unsigned i=0u;i<n;++i){
            coeff[i]=i==0u?.25f:i==n-1u?.125f:i==n/2u?-.0625f:0.f;
            row.fixture_crc=(row.fixture_crc^bits(coeff[i]))*16777619u;
        }
        if(!cp100fx_spatial_bench_bind_ir(ctx,coeff,n)){row.flags|=DSP_BENCH_ERR_SETUP;goto done;}
        row.state_words+=n;
    }
#endif
    if(!configure(c,ctx)){row.flags|=DSP_BENCH_ERR_PARAM;goto done;}
#ifndef CP100FX_DSP_BENCH_HOST
    if(c->module==DSP_BENCH_IR&&!prepare_ir(ctx)){row.flags|=DSP_BENCH_ERR_SETUP;goto done;}
#endif
    if(mode1()!=before){row.flags|=DSP_BENCH_ERR_MODE1;goto done;}
    (void)run_phases(c,ctx,&row,g_dsp_bench_report->budget_cycles);
#ifndef CP100FX_DSP_BENCH_HOST
    if(c->module==DSP_BENCH_NAM)row.jobs=((cp100fx_nam_context_t *)ctx)->blocks;
    if(c->module==DSP_BENCH_IR){
        cp100fx_ir_context_t *ir=ctx;
        row.jobs=ir->ir_jobs;row.misses=ir->ir_misses;
        if(ir->ir_misses||ir->inflight||ir->ir_state!=IR_OFF)row.flags|=DSP_BENCH_ERR_STATE;
    }
#endif
done:
    if(mode1()!=before)row.flags|=DSP_BENCH_ERR_MODE1;
    /* MODE1 corruption is fatal to the run; do not touch/reuse context. */
    if(ctx&&!fixed&&!(row.flags&DSP_BENCH_ERR_MODE1)){
#ifndef CP100FX_DSP_BENCH_HOST
        if(c->module==DSP_BENCH_ER)(void)cp100fx_sdram_pool_release(0x4552424eu);
        if(spatial_mem.ring[1])(void)cp100fx_spatial_memory_release(&spatial_mem,1u,1);
        if(spatial_mem.ring[0])(void)cp100fx_spatial_memory_release(&spatial_mem,0u,1);
#endif
        if(coeff)(void)cp100fx_fx_pool_release(2u);
        (void)cp100fx_fx_pool_release(1u);
    }
    g_dsp_bench_report->rows[g_dsp_bench_report->rows_written]=row;
    if(row.flags)++g_dsp_bench_report->failed_rows;
    ++g_dsp_bench_report->rows_written; /* publish only a complete row */
    g_dsp_bench_words=17u+108u*g_dsp_bench_report->rows_written;
}

#if CP100FX_TREMOLO_FAST_SAW
/* Target libm comparison, not CPU timing. Cover every shaping value and
 * the complete normal phase range with 257 points per exponent bin. */
static void tremolo_saw_probe(void)
{
    unsigned bad=0u,points=0u,before=mode1();
    float max_abs=0.f,max_rel=0.f;
    g_tremolo_saw_probe_status=1u;
    for(unsigned wire=0u;wire<=127u;++wire){
        float m=legacy_tremolo_lfo_mod((fx_u8)wire).normalized;
        float exponent=m<.5f?1.f-1.5f*m:1.f-1.5f*(m-.5f);
        cp100fx_tremolo_saw_t s;
        cp100fx_tremolo_saw_prepare(&s,exponent);
        if(cp100fx_tremolo_saw_eval(&s,0.f)!=0.f||cp100fx_tremolo_saw_eval(&s,1.f)!=1.f)bad=1u;
        float scale=.5f;
        for(unsigned k=1u;k<=24u;++k,scale*=.5f){
            for(unsigned j=0u;j<=256u;++j){
                float x=(1.f+(float)j*(1.f/256.f))*scale;
                float y=cp100fx_tremolo_saw_eval(&s,x),ref=powf(x,exponent);
                float e=fabsf(y-ref),rel=e/ref;
                if(!(y>=0.f&&y<=1.f&&e<=1e-6f&&rel<=4e-6f))bad=1u;
                if(e>max_abs)max_abs=e;
                if(rel>max_rel)max_rel=rel;
                ++points;
            }
        }
    }
    g_tremolo_saw_probe_points=points;
    g_tremolo_saw_probe_max_abs=max_abs;g_tremolo_saw_probe_max_rel=max_rel;
    g_tremolo_saw_probe_status=bad||mode1()!=before?3u:2u;
}
#endif

#if CP100FX_TREMOLO_SINE_PROBE
static void tremolo_sine_probe(void)
{
    unsigned bad=0u,points=0u,before=mode1();
    float max_abs=0.f;
    g_tremolo_sine_probe_status=1u;
    for(unsigned wire=0u;wire<=127u;++wire){
        float shape=legacy_tremolo_lfo_mod((fx_u8)wire).shaping;
        /* Include every eighth phase and the final wrap-adjacent index. */
        for(unsigned j=0u;j<=8192u;++j){
            unsigned index=j==8192u?65535u:8u*j;
            float v=legacy_lfo_bipolar(index);
            float ref=.5f*(1.f+(1.f+shape)*(v/(shape+fabsf(v))));
            float y=cp100fx_tremolo_sine_fast(index,shape),err=fabsf(y-ref);
            if(!(err<=1e-6f))bad=1u;
            if(err>max_abs)max_abs=err;
            ++points;
        }
    }
    g_tremolo_sine_probe_points=points;g_tremolo_sine_probe_max_abs=max_abs;
    g_tremolo_sine_probe_status=bad||mode1()!=before?3u:2u;
}
#endif

#if CP100FX_DSP_BENCH_EQ && CP100FX_EQ_ASM_PROBE && !defined(CP100FX_DSP_BENCH_HOST)
/* Vector biquad() API, CCES SHARC C/C++ library manual, pp 3-188/189.
 * The coefficients are signed feedback and ordered a2,a1,b2,b1,b0.
 * A separate stopped-audio microbenchmark: no production dependency.
 * Same three sections, 32 frames, continuous state, distinct L/R inputs.
 * All layout/packing and oracle comparison outside the timed interval. */
static const float pm biquad_coeffs[15]={
    -.125f,.5f,.0625f,.125f,.75f,
    -.25f,.375f,.125f,-.0625f,.875f,
    -.0625f,.25f,-.125f,.25f,.625f
};
static void biquad_core_probe(unsigned budget)
{
    enum {ROWS=6,HEADER=10,ROW=8,BLOCKS=128};
    unsigned *report=cp100fx_sdram_pool_allocate(0x42495150u,HEADER+ROWS*ROW);
    if(!report){g_biquad_probe_status=4u;return;}
    memset(report,0,(HEADER+ROWS*ROW)*sizeof(unsigned));
    report[0]=0x42495131u;report[1]=1u;report[2]=1u;
    report[3]=HEADER;report[4]=ROW;report[5]=0u;
    report[6]=FRAMES;report[7]=3u;report[8]=BLOCKS;report[9]=budget;
    g_biquad_probe_report=report;g_biquad_probe_words=HEADER;
    g_biquad_probe_status=1u;
    unsigned failed=0u,before=mode1();
    unsigned t0=ticks(),empty=ticks()-t0;
    legacy_biquad c[3];
    for(unsigned k=0;k<3u;++k){
        c[k].a2=biquad_coeffs[5u*k];c[k].a1=biquad_coeffs[5u*k+1u];
        c[k].b2=biquad_coeffs[5u*k+2u];c[k].b1=biquad_coeffs[5u*k+3u];
        c[k].b0=biquad_coeffs[5u*k+4u];
    }
    for(unsigned method=0;method<3u;++method){
        for(unsigned channels=1;channels<=2u;++channels){
            float input[2][FRAMES],output[2][FRAMES],ref[2][FRAMES];
            float libstate[2][6]={{0}};
            legacy_df2_state oracle[2][3]={{{0}}},state[2][3]={{{0}}};
            cp100fx_eq_cascade_t cascade;
            float scratch[2u*FRAMES+1u],*data=cp100fx_eq_even(scratch);
            cp100fx_eq_job_t job;
            cp100fx_eq_cascade_reset(&cascade,3u);
            for(unsigned k=0;k<3u;++k)
                cp100fx_eq_pack_df2(cp100fx_eq_even(cascade.raw)+k*CP100FX_EQ_SECTION_WORDS,&c[k]);
            job.data=data;job.sections=cp100fx_eq_even(cascade.raw);
            job.frames=FRAMES;job.stereo=channels==2u;job.cuts=0u;
            unsigned mn=0xffffffffu,mx=0u,sum=0u,hi=0u,flags=0u;
            float maxerr=0.f;
            for(unsigned n=0;n<BLOCKS;++n){
                for(unsigned j=0;j<channels;++j)for(unsigned i=0;i<FRAMES;++i){
                    unsigned v=(n*FRAMES+i)*37u+j*53u;
                    float x=((float)(v&255u)-128.f)*(1.f/512.f);
                    input[j][i]=x;data[channels*i+j]=x;
                    ref[j][i]=legacy_df2_cascade(oracle[j],c,3u,x);
                }
                unsigned start=ticks();
                if(method==0u){
                    for(unsigned j=0;j<channels;++j)for(unsigned i=0;i<FRAMES;++i){
                        float x=input[j][i];
                        for(unsigned k=0;k<3u;++k){
                            float w=(x+state[j][k].w2*c[k].a2)+state[j][k].w1*c[k].a1;
                            x=(state[j][k].w2*c[k].b2+state[j][k].w1*c[k].b1)+w*c[k].b0;
                            state[j][k].w2=state[j][k].w1;state[j][k].w1=w;
                        }
                        output[j][i]=x;
                    }
                }else if(method==1u){
                    biquad(input[0],output[0],biquad_coeffs,libstate[0],FRAMES,3);
                    if(channels==2u)biquad(input[1],output[1],biquad_coeffs,libstate[1],FRAMES,3);
                }else cp100fx_eq_cascade_run(&job);
                unsigned dt=ticks()-start;
                if(dt>=empty)dt-=empty;else dt=0u;
                if(dt<mn)mn=dt;if(dt>mx)mx=dt;
                unsigned old=sum;sum+=dt;if(sum<old)++hi;
                if(mode1()!=before){flags|=2u;break;}
                for(unsigned j=0;j<channels;++j)for(unsigned i=0;i<FRAMES;++i){
                    float y=method==2u?data[channels*i+j]:output[j][i];
                    float error=fabsf(y-ref[j][i]);
                    if(!(error<=2e-6f))flags|=1u;
                    if(error>maxerr)maxerr=error;
                }
            }
            unsigned *row=report+HEADER+ROW*report[5];
            word_float_t u;u.f=maxerr;
            row[0]=method;row[1]=channels;row[2]=mn;row[3]=mx;
            row[4]=sum;row[5]=hi;row[6]=u.u;row[7]=flags;
            ++report[5];g_biquad_probe_words=HEADER+ROW*report[5];
            if(flags)++failed;
            if(flags&2u)goto finished;
        }
    }
finished:
    report[2]=failed?3u:2u;g_biquad_probe_status=report[2];
}
#endif

#if CP100FX_TREMOLO_CONTROL_PROBE
/* Independent scalar waveform oracle, all Shape values, both smooth
 * waves, representative normal/fast rates and wrap-adjacent phases. */
static void tremolo_control_probe(void)
{
    unsigned bad=0u,points=0u,segments=0u,before=mode1();
    float max_abs=0.f;
    const float steps[]={.000001f,.00017f,.000301f,.020833334f};
    g_tremolo_control_probe_status=1u;
    for(unsigned wire=0u;wire<128u;++wire){
        legacy_tremolo_modulation mod=legacy_tremolo_lfo_mod((fx_u8)wire);
        float m=mod.normalized,exp=m<.5f?1.f-1.5f*m:1.f-1.5f*(m-.5f);
        cp100fx_tremolo_saw_t saw;cp100fx_tremolo_saw_prepare(&saw,exp);
        for(unsigned type=0u;type<=2u;type+=2u)
            for(unsigned k=0u;k<4u;++k)
                for(unsigned j=0u;j<=512u;++j){
                    float p=(float)j*(1.f/512.f),a,da,z,dz,step=steps[k];
                    unsigned n=cp100fx_tremolo_segment(type,p,step,8u,1,mod,&saw,&a,&da,&z,&dz);
                    if(n==8u)++segments;
                    for(unsigned i=0u;i<n;++i){
                        float q=cp100fx_tremolo_phase_b(p);
                        float ar=type==0u?legacy_tremolo_sine(p,mod.shaping,0):powf(m<.5f?1.f-p:p,exp);
                        float zr=type==0u?legacy_tremolo_sine(q,mod.shaping,0):powf(m<.5f?1.f-q:q,exp);
                        float err=fabsf(a-ar),errb=fabsf(z-zr);
                        if(!(err<=.002f&&errb<=.002f&&a>=-.002f&&a<=1.002f&&z>=-.002f&&z<=1.002f))bad=1u;
                        if(err>max_abs)max_abs=err;
                        if(errb>max_abs)max_abs=errb;
                        points+=2u;p=cp100fx_tremolo_phase_next(p,step);a+=da;z+=dz;
                    }
                }
    }
    g_tremolo_control_probe_points=points;g_tremolo_control_probe_segments=segments;
    g_tremolo_control_probe_max_abs=max_abs;
    g_tremolo_control_probe_status=bad||!segments||mode1()!=before?3u:2u;
}
#endif

void cp100fx_dsp_bench_run(void)
{
    dsp_bench_report_t *report;
    unsigned int i,a,b,pmctl=0u,hz=0u,budget=0u;
    g_dsp_bench_status=DSP_BENCH_RUNNING;g_dsp_bench_words=0u;
    g_tremolo_saw_probe_status=g_tremolo_saw_probe_points=0u;
    g_tremolo_saw_probe_max_abs=g_tremolo_saw_probe_max_rel=0.f;
    g_tremolo_sine_probe_status=g_tremolo_sine_probe_points=0u;g_tremolo_sine_probe_max_abs=0.f;
    g_biquad_probe_report=0;g_biquad_probe_status=g_biquad_probe_words=0u;
    g_tremolo_control_probe_status=g_tremolo_control_probe_points=g_tremolo_control_probe_segments=0u;
    g_tremolo_control_probe_max_abs=0.f;
    g_fira_bench_status=g_fira_bench_words=0u;g_fira_bench_report=0;
    g_dsp_bench_report=0;
#ifdef CP100FX_DSP_BENCH_HOST
    report=&host_report;hz=400000000u;budget=262144u;
#else
    /* Same PLL arithmetic as audio_perf_core.h. Reject unknown clocks. */
    pmctl=*pPMCTL;
    {
        unsigned int mult=pmctl&63u,shift=((pmctl>>8)&1u)+((pmctl>>6)&3u);
        if(mult&&!(pmctl&((1u<<15)|(1u<<9)))){
            hz=(CP100FX_CLKIN_HZ*mult)>>shift;
            if(hz>=100000000u&&hz<=450000000u)budget=(FRAMES*CP100FX_PCG_LRCK_DIV*mult)>>shift;
        }
    }
    if(!budget){g_dsp_bench_status=DSP_BENCH_SETUP_FAILED;return;}
    /* Benchmark only: unique owner, no live DMA or other pool consumers. */
    report=cp100fx_sdram_pool_allocate(0x42454e43u,WORDS(sizeof *report));
    if(!report){g_dsp_bench_status=DSP_BENCH_SETUP_FAILED;return;}
#endif
    memset(report,0,sizeof *report);
    report->magic=DSP_BENCH_MAGIC;report->version=DSP_BENCH_VERSION;
    report->status=DSP_BENCH_RUNNING;report->header_words=17u;report->row_words=108u;
    report->capacity=DSP_BENCH_CAPACITY;report->expected_rows=(unsigned int)CASE_COUNT;
    report->pmctl=pmctl;report->mode1=mode1();report->frames=FRAMES;
    report->core_hz=hz;report->budget_cycles=budget;report->sample_rate_rounded=CP100FX_AUDIO_SAMPLE_RATE_HZ;
#ifndef CP100FX_DSP_BENCH_HOST
    report->expected_rows+=2u;report->clock_kind=1u; /* EMUCLK */
    cp100fx_dsp_chain_init(); /* owns fixed NAM/Gate/IR contexts and SRAM pool */
#else
    cp100fx_fx_pool_init();report->clock_kind=0u; /* fake host counter */
#endif
    a=ticks();b=ticks();report->empty_ticks=b-a;
    g_dsp_bench_report=report;g_dsp_bench_words=17u;
    for(i=0u;i<CASE_COUNT;++i){
        void *fixed=0;
#ifndef CP100FX_DSP_BENCH_HOST
        if(cases[i].module==DSP_BENCH_GATE)fixed=cp100fx_dsp_context(CP100FX_DSP_MODULE_GATE);
#endif
        run_case(&cases[i],fixed);
        if(report->rows[i].flags&DSP_BENCH_ERR_MODE1)goto finish;
    }
#ifndef CP100FX_DSP_BENCH_HOST
    {
        const bench_case_t nam={DSP_BENCH_NAM,0,&cp100fx_nam},ir={DSP_BENCH_IR,0,&cp100fx_ir};
        void *ctx=cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM);
        if(!ctx){++report->failed_rows;goto finish;}
        run_case(&nam,ctx);
        if(report->rows[report->rows_written-1u].flags&DSP_BENCH_ERR_MODE1)goto finish;
        ctx=cp100fx_dsp_context(CP100FX_DSP_MODULE_IR);
        if(!ctx){++report->failed_rows;goto finish;}
        run_case(&ir,ctx);
    }
#endif
finish:
    report->status=report->failed_rows||report->rows_written!=report->expected_rows?
        DSP_BENCH_FAILED:DSP_BENCH_DONE;
    /* Separate stopped-audio FIRA probe: no reuse after IR or MODE1 fault.
     * Budget failures in isolated CPU spatial rows do not prevent it. */
    if(report->rows_written==report->expected_rows){
#ifdef CP100FX_DSP_BENCH_HOST
        if(!report->failed_rows)cp100fx_fira_bench_run(budget);
#else
        if(report->rows[report->rows_written-1u].module==DSP_BENCH_IR&&
           !report->rows[report->rows_written-1u].flags)
            cp100fx_fira_bench_run(budget);
#endif
    }
#if CP100FX_TREMOLO_FAST_SAW
    if(report->rows_written==report->expected_rows&&mode1()==report->mode1)tremolo_saw_probe();
#endif
#if CP100FX_TREMOLO_SINE_PROBE
    if(report->rows_written==report->expected_rows&&mode1()==report->mode1)tremolo_sine_probe();
#endif
#if CP100FX_DSP_BENCH_EQ && CP100FX_EQ_ASM_PROBE && !defined(CP100FX_DSP_BENCH_HOST)
    if(report->rows_written==report->expected_rows&&mode1()==report->mode1)biquad_core_probe(budget);
#endif
#if CP100FX_TREMOLO_CONTROL_PROBE
    if(report->rows_written==report->expected_rows&&mode1()==report->mode1)tremolo_control_probe();
#endif
    g_dsp_bench_status=report->status;
}
#endif
