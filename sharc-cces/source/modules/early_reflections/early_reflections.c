#include "early_reflections.h"
#include "../../config.h"
#include <float.h>
#include <string.h>

#define NONE CP100FX_ER_NONE
static void init_voice(cp100fx_er_voice_t *v,float *ring,const cp100fx_er_controls_t *c)
{
    memset(v,0,sizeof *v);
    memset(ring,0,CP100FX_ER_RING_WORDS*sizeof(float));
    v->dsp.ring=ring;
    cp100fx_er_set_size(&v->dsp,(fx_u8)c->size);
    v->wet=v->target_wet=c->wet;v->target_dry=c->dry;
    fx_tail_init(&v->tail);
    v->tail.tails=c->tails;
}
int cp100fx_er_bind(cp100fx_er_context_t *ctx,float *rings,unsigned words)
{
    if(!ctx||!rings||words<CP100FX_ER_EXTERNAL_WORDS)return 0;
    memset(ctx,0,sizeof *ctx);ctx->rings=rings;return 1;
}
static void prepare_voice(cp100fx_er_context_t *ctx,unsigned index,const cp100fx_er_controls_t *c)
{
    init_voice(&ctx->voice[index],ctx->rings+index*CP100FX_ER_RING_WORDS,c);
}
static int reset(void *storage)
{
    cp100fx_er_context_t *ctx=storage;
    cp100fx_er_controls_t c;
    if(!ctx->initialized||!ctx->rings)return 0;
    c=ctx->snapshots[ctx->generation&1u];
    c.voice=NONE;c.serial=0u;
    prepare_voice(ctx,0u,&c);
    ctx->voice[0].tail.enabled=c.enabled;
    ctx->active=0u;ctx->retiring=NONE;ctx->active_busy=c.enabled;
    ctx->snapshots[0]=ctx->snapshots[1]=c;
    ctx->generation=ctx->applied=ctx->applied_serial=ctx->fault=0u;
    return 1;
}
static int init(void *storage)
{
    cp100fx_er_context_t *ctx=storage;
    cp100fx_er_controls_t c={32u,48u,0u,1u,NONE,0u,0.f,1.f};
    if(!ctx->rings)return 0;
    c.wet=cp100fx_er_wet((fx_u8)c.mix);c.dry=legacy_rv_dry(c.mix);
    ctx->snapshots[0]=ctx->snapshots[1]=c;ctx->generation=0u;ctx->initialized=1u;
    return reset(ctx);
}
static int needs(const void *storage)
{
    const cp100fx_er_context_t *ctx=storage;
    if(!ctx->initialized||ctx->fault)return 0;
    return ctx->snapshots[ctx->generation&1u].enabled||ctx->active_busy||
        ctx->retiring!=NONE||ctx->snapshots[ctx->generation&1u].serial!=ctx->applied_serial;
}
/* Foreground single writer. ISR cannot acquire the spare until publication.
 * A pending geometry/restart owns that spare; reject a second preparation
 * until audio has applied it and retired the previous voice. */
static int parameter(void *storage,unsigned id,unsigned value)
{
    cp100fx_er_context_t *ctx=storage;
    cp100fx_er_controls_t c;
    unsigned next,prepare=0u,pending;
    if(!ctx->initialized)return 0;
    if(ctx->fault)return id==CP100FX_DSP_PARAM_ENABLE&&!value;
    c=ctx->snapshots[ctx->generation&1u];
    pending=c.serial!=ctx->applied_serial;
    if(id==CP100FX_DSP_PARAM_ENABLE){
        if(value>1u)return 0;
        if(value&&!c.enabled&&!ctx->active_busy&&!pending)prepare=1u;
        c.enabled=value;
    }else if(id==CP100FX_DSP_PARAM_FX_TAILS){
        if(value>1u)return 0;
        c.tails=value;
    }else if(id==CP100FX_DSP_PARAM_FX_BASE){
        if(value>127u)return 0;
        c.mix=value;c.wet=cp100fx_er_wet((fx_u8)value);c.dry=legacy_rv_dry(value);
    }else if(id==CP100FX_DSP_PARAM_FX_BASE+1u){
        if(value>127u)return 0;
        if(value==c.size)return 1;
        if(pending)return 0;
        c.size=value;prepare=1u;
    }else return 0;
    if(prepare){
        if(ctx->retiring!=NONE)return 0;
        c.voice=ctx->active^1u;
        prepare_voice(ctx,c.voice,&c);
        ++c.serial;
    }
    next=ctx->generation+1u;
    ctx->snapshots[next&1u]=c;
    ctx->generation=next; /* publish last */
    return 1;
}
static void apply(cp100fx_er_context_t *ctx)
{
    unsigned generation=ctx->generation;
    cp100fx_er_controls_t c;
    cp100fx_er_voice_t *v;
    if(generation==ctx->applied)return;
    c=ctx->snapshots[generation&1u];
    v=&ctx->voice[ctx->active];
    if(c.serial!=ctx->applied_serial){
        float dry=v->tail.dry;
        if(fx_tail_active(&v->tail)){
            (void)fx_tail_set(&v->tail,FX_TAILS,c.tails);
            (void)fx_tail_set(&v->tail,FX_ENABLE,0u);
            ctx->retiring=ctx->active;
        }
        ctx->active=c.voice;
        v=&ctx->voice[ctx->active];
        v->tail.dry=dry;
        ctx->applied_serial=c.serial;
    }
    v->target_wet=c.wet;v->target_dry=c.dry;
    (void)fx_tail_set(&v->tail,FX_TAILS,c.tails);
    (void)fx_tail_set(&v->tail,FX_ENABLE,c.enabled);
    if(ctx->retiring!=NONE)
        (void)fx_tail_set(&ctx->voice[ctx->retiring].tail,FX_TAILS,c.tails);
    ctx->applied=generation;
}
static inline cp100fx_er_pair tick(cp100fx_er_voice_t *v,float mono)
{
    cp100fx_er_pair y;
    /* With enabled send/wet at unity and dry at its target, the legacy
     * saturated ramps are exact no-ops. Keep release and geometry
     * retirement on the original path. */
    if(!v->tail.enabled||v->tail.send!=1.f||v->tail.wet!=1.f||
       v->tail.dry!=v->target_dry)
        fx_tail_tick(&v->tail,v->target_dry);
    mono*=v->tail.send;
    if(!v->parity){v->wet=fx_approach(v->wet,v->target_wet);v->held=cp100fx_er_core(&v->dsp,mono);}
    v->parity^=1u;
    {
        legacy_rv_pair pair=cp100fx_er_fir_pair(&v->fir[0],&v->fir[1],v->held.a*v->wet,v->held.b*v->wet);
        y.a=pair.a;y.b=pair.b;
    }
    fx_tail_observe(&v->tail,mono,y.a,y.b,3u*FX_SAMPLE_RATE);
    return (cp100fx_er_pair){y.a*v->tail.wet,y.b*v->tail.wet};
}
static int process(void *storage,cp100fx_dsp_block_t *block)
{
    cp100fx_er_context_t *ctx=storage;
    cp100fx_er_voice_t *v;
    float left[CP100FX_AUDIO_BLOCK_FRAMES],right[CP100FX_AUDIO_BLOCK_FRAMES];
    unsigned i;
    if(!needs(ctx))return 0;
    if(!block||!block->left||!block->right||block->left==block->right||
       !block->frames||block->frames>CP100FX_AUDIO_BLOCK_FRAMES){ctx->fault=1u;return -1;}
    apply(ctx);
    v=&ctx->voice[ctx->active];
    if(!fx_tail_active(&v->tail)&&ctx->retiring==NONE){ctx->active_busy=0u;return 0;}
    for(i=0u;i<block->frames;++i){
        float l=block->left[i],r=block->right[i];
        cp100fx_er_pair y={0.f,0.f};
        if(!(l>=-FLT_MAX&&l<=FLT_MAX&&r>=-FLT_MAX&&r<=FLT_MAX)){ctx->fault=1u;return -1;}
        if(fx_tail_active(&v->tail))y=tick(v,.5f*l+.5f*r);
        if(ctx->retiring!=NONE){
            cp100fx_er_voice_t *old=&ctx->voice[ctx->retiring];
            cp100fx_er_pair z=tick(old,0.f);
            y.a+=z.a;y.b+=z.b;if(!fx_tail_active(&old->tail))ctx->retiring=NONE;
        }
        left[i]=l*v->tail.dry+y.a;right[i]=r*v->tail.dry+y.b;
        if(!(left[i]>=-FLT_MAX&&left[i]<=FLT_MAX&&right[i]>=-FLT_MAX&&right[i]<=FLT_MAX)){
            ctx->fault=1u;return -1;
        }
    }
    ctx->active_busy=(unsigned)fx_tail_active(&v->tail);
    for(i=0u;i<block->frames;++i){block->left[i]=left[i];block->right[i]=right[i];}
    return 1;
}
const cp100fx_dsp_ops_t cp100fx_early_reflections_stereo={
    CP100FX_FX_TYPE_EARLY_REFLECTIONS,CP100FX_DSP_STEREO,sizeof(cp100fx_er_context_t),
    init,reset,needs,process,parameter,0
};
