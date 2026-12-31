#include "../config.h"
#if CP100FX_DSP_BENCH
#include "spatial_bench.h"
#include "dsp_bench.h"
#include "../modules/spatial/fx_delay.h"
#if CP100FX_DSP_BENCH_REVERB
#include "../modules/spatial/fx_reverb_classic.h"
#include "../modules/spatial/fx_reverb_spatial.h"
#include "../modules/spatial/fx_reverb_nonlinear.h"
#include "../modules/spatial/fx_reverb_legacy_spring.h"
#include "../modules/spring/fx_reverb_spring_parametric.h"
#include "../modules/spring/fx_reverb_spring_hybrid.h"
#endif

/* Standalone harness: control and process never preempt one another. */
static unsigned parameter_id(unsigned p)
{
    switch(p){
    case CP100FX_DSP_PARAM_ENABLE:return FX_ENABLE;
    case CP100FX_DSP_PARAM_FX_TAILS:return FX_TAILS;
    case CP100FX_DSP_PARAM_FX_TIME_MS:return FX_TIME_MS;
    case CP100FX_DSP_PARAM_FX_TYPE:return FX_TYPE;
    default:return p>=CP100FX_DSP_PARAM_FX_BASE&&p<CP100FX_DSP_PARAM_FX_BASE+32u?
        p-CP100FX_DSP_PARAM_FX_BASE:~0u;
    }
}
#define SPATIAL(N) \
typedef struct {float *primary,*spare;fx_##N state;} N##_bench; \
static int N##_init(void *p){N##_bench *s=p;return fx_##N##_init(&s->state,s->primary,s->spare,fx_##N##_voice_words);} \
static int N##_reset(void *p){N##_bench *s=p;fx_##N##_reset(&s->state);return 1;} \
static int N##_needs(const void *p){const N##_bench *s=p;return fx_##N##_active(&s->state);} \
static int N##_param(void *p,unsigned id,unsigned v){N##_bench *s=p;return fx_##N##_set(&s->state,parameter_id(id),v);} \
static int N##_process(void *p,cp100fx_dsp_block_t *b){N##_bench *s=p;return fx_##N##_process(&s->state,(fx_block){b->left,b->right,b->frames});} \
const cp100fx_dsp_ops_t cp100fx_bench_##N##_stereo={0u,CP100FX_DSP_STEREO,sizeof(N##_bench),N##_init,N##_reset,N##_needs,N##_process,N##_param,0};
SPATIAL(delay)
#if CP100FX_DSP_BENCH_REVERB
SPATIAL(reverb_classic)
SPATIAL(reverb_spatial)
SPATIAL(reverb_nonlinear)
SPATIAL(reverb_legacy_spring)
#undef SPATIAL
#define SPRING(N) \
static int N##_init(void *p){fx_reverb_##N##_init(p);return 1;} \
static int N##_reset(void *p){fx_reverb_##N##_reset(p);return 1;} \
static int N##_needs(const void *p){return fx_reverb_##N##_active(p);} \
static int N##_param(void *p,unsigned id,unsigned v){return fx_reverb_##N##_set(p,parameter_id(id),v);} \
static int N##_mono(void *p,cp100fx_dsp_block_t *b){return fx_reverb_##N##_process_mono(p,b->left,b->frames);} \
static int N##_stereo(void *p,cp100fx_dsp_block_t *b){return fx_reverb_##N##_process(p,(fx_block){b->left,b->right,b->frames});} \
const cp100fx_dsp_ops_t cp100fx_bench_##N##_mono={0u,CP100FX_DSP_MONO,sizeof(fx_reverb_##N),N##_init,N##_reset,N##_needs,N##_mono,N##_param,0}; \
const cp100fx_dsp_ops_t cp100fx_bench_##N##_stereo={0u,CP100FX_DSP_STEREO,sizeof(fx_reverb_##N),N##_init,N##_reset,N##_needs,N##_stereo,N##_param,0};
SPRING(spring_parametric)
SPRING(spring_hybrid)
#undef SPRING
#endif

unsigned cp100fx_spatial_bench_ring_words(unsigned module)
{
    switch(module){
    case DSP_BENCH_DELAY:return fx_delay_voice_words;
#if CP100FX_DSP_BENCH_REVERB
    case DSP_BENCH_RV_CLASSIC:return fx_reverb_classic_voice_words;
    case DSP_BENCH_RV_SPATIAL:return fx_reverb_spatial_voice_words;
    case DSP_BENCH_RV_NONLINEAR:return fx_reverb_nonlinear_voice_words;
    case DSP_BENCH_RV_LEGACY_SPRING:return fx_reverb_legacy_spring_voice_words;
#endif
    default:return 0u;
    }
}
int cp100fx_spatial_bench_bind(unsigned module,void *p,float *primary,float *spare)
{
    if(!p||!primary)return 0;
#define BIND(ID,N) case ID:{N##_bench *s=p;s->primary=primary;s->spare=spare;return 1;}
    switch(module){
    BIND(DSP_BENCH_DELAY,delay)
#if CP100FX_DSP_BENCH_REVERB
    BIND(DSP_BENCH_RV_CLASSIC,reverb_classic)
    BIND(DSP_BENCH_RV_SPATIAL,reverb_spatial)
    BIND(DSP_BENCH_RV_NONLINEAR,reverb_nonlinear)
    BIND(DSP_BENCH_RV_LEGACY_SPRING,reverb_legacy_spring)
#endif
    default:return 0;
    }
#undef BIND
}
#if CP100FX_DSP_BENCH_REVERB
int cp100fx_spatial_bench_bind_ir(void *ctx,const float *coeff,unsigned taps)
{return fx_reverb_spring_hybrid_bind_ir(ctx,FX_SPRING_TANK,coeff,taps);}
#endif
#endif
