#include "resonance_filter.h"
#include "../../config.h"
#include <float.h>
#include <string.h>

/* Native hot path uses the original deterministic provider directly.
 * Generic injected-provider legacy kernel remains unchanged for tests. */
static inline int rf_modulate_hot(legacy_rf_state *s,const legacy_rf_controls *c,float x,float *mod)
{
    if(c->mode==1u){
        float a=s->envelope>=x?c->release:c->attack;
        s->envelope=s->envelope*a+x*(1.0f-a);
        float m=s->envelope*c->threshold;
        *mod=m>.5f?.5f:m;
    }else if(c->mode==2u)*mod=c->external;
    else{
        float p=s->phase+c->step;if(p>1)p=0;
        if(c->lfo==0u){s->phase=p;*mod=p>.5f?1-p:p;return 1;}
        static const float periods[7]={0,1,.5f,1.0f/3.0f,.25f,1.0f/6.0f,.125f};
        int trigger=c->lfo==1u?p==0:s->random_phase>periods[c->lfo];
        s->phase=p;
        if(trigger){
            s->seed=legacy_rf_original_random(s->seed,0);
            s->target=(float)(int32_t)s->seed*0x1p-32f;
            if(c->lfo!=1u)s->random_phase=0;
        }
        if(s->held<s->target)s->held+=.001f;
        else if(s->held>s->target){s->held-=.001f;if(s->held<0)s->held=0;}
        s->random_phase+=c->step;*mod=s->held;
    }
    return 1;
}

static inline float rf_core_hot(legacy_rf_state *s,const legacy_rf_controls *c,float x,float mod)
{
    float f=(mod*mod)*(4.0f*c->hi)+c->lo,r=1.0f-f,rounded=1.0f-r;
    float q=((5.6f*r)*r+rounded)*(.5f*r);
    float feedback=c->resonance*(1.0f+q);
    float g=(.8f*rounded)*r+f,pole=(g+g)-1.0f;
    float v=x-s->stage[3]*feedback;
    float y1=g*(v+s->previous_input)-s->stage[0]*pole;
    float y2=g*(s->stage[0]+y1)-s->stage[1]*pole;
    float y3=g*(s->stage[1]+y2)-s->stage[2]*pole;
    float y4=g*(s->stage[2]+y3)-s->stage[3]*pole;
    y4-=y4*(y4*y4)*0x1.555582p-3f;
    s->previous_input=v;s->stage[0]=y1;s->stage[1]=y2;s->stage[2]=y3;s->stage[3]=y4;
    float wet=c->filter==0u?y4:c->filter==1u?v-y4:3.0f*(y3-y4);
    return (wet*c->wet-.5f*(x*c->dry))*c->volume;
}

static inline int rf_hot(legacy_rf_state *s,const legacy_rf_controls *c,float x,float *out)
{
    if(!c->enabled){*out=x;return 1;}
    if(c->mode>2u||c->filter>2u||c->lfo>6u)return 0;
    float mod;
    if(!rf_modulate_hot(s,c,x,&mod))return 0;
    *out=rf_core_hot(s,c,x,mod);return 1;
}

static void stereo_state_get_controls(const cp100fx_resonance_filter_instance_t *s, cp100fx_resonance_filter_controls_t *c);
static int prepare_controls(cp100fx_resonance_filter_controls_t *c, unsigned parameter, unsigned value);
static void stereo_state_apply(cp100fx_resonance_filter_instance_t *s, const cp100fx_resonance_filter_controls_t *c);
static void stereo_state_init(cp100fx_resonance_filter_instance_t *s);
static void stereo_state_reset(cp100fx_resonance_filter_instance_t *s);
static int stereo_state_process(cp100fx_resonance_filter_instance_t *s,fx_block b);
static void mono_state_init(cp100fx_resonance_filter_mono_instance_t *s);
static void mono_state_reset(cp100fx_resonance_filter_mono_instance_t *s);
static void mono_state_get_controls(const cp100fx_resonance_filter_mono_instance_t *s, cp100fx_resonance_filter_controls_t *c);
static void mono_state_apply(cp100fx_resonance_filter_mono_instance_t *s, const cp100fx_resonance_filter_controls_t *c);
static int mono_state_process(cp100fx_resonance_filter_mono_instance_t *s, float *left, unsigned frames);

static void defaults(cp100fx_resonance_filter_controls_t *c)
{
    *c = (cp100fx_resonance_filter_controls_t){0};
    const fx_u8 defaults[13]={63,0,0,48,32,64,32,32,16,32,32,64,0};
    for(unsigned i=0;i<13;i++)(void)prepare_controls(c,i,defaults[i]);
    c->c.enabled=1;
}

static void stereo_state_reset(cp100fx_resonance_filter_instance_t *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);s->state[0].seed=s->state[1].seed=1;
}
static void stereo_state_init(cp100fx_resonance_filter_instance_t *s)
{
    memset(s,0,sizeof *s);
    cp100fx_resonance_filter_controls_t c;
    defaults(&c);
    stereo_state_apply(s,&c);
    stereo_state_reset(s);
}
static void stereo_state_get_controls(const cp100fx_resonance_filter_instance_t *s, cp100fx_resonance_filter_controls_t *c)
{
    c->c = s->c;
    c->rate = s->rate;
}

static int prepare_controls(cp100fx_resonance_filter_controls_t *c, unsigned p, unsigned v)
{
    if (p == FX_TIME_MS) {
        if (v > 65535u) return 0;
        c->c.time_ms = (fx_u16)v;
        c->c.step = v ? (1.f/48.f)/v : legacy_rf_step((fx_u8)c->rate);
        return 1;
    }
    if (p >= 13u || v > 127u || !legacy_rf_set(&c->c,p,(fx_u8)v)) return 0;
    if (p == 3u) {
        c->rate = v;
        if (c->c.time_ms) c->c.step = (1.f/48.f)/c->c.time_ms;
    }
    return 1;
}

static void stereo_state_apply(cp100fx_resonance_filter_instance_t *s, const cp100fx_resonance_filter_controls_t *c)
{
    s->c = c->c;
    s->rate = c->rate;
}


static int stereo_state_process(cp100fx_resonance_filter_instance_t *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for(unsigned i=0;i<b.frames;i++){
            float l=b.left[i],r=b.right[i],a=l,z=r,g;
            (void)rf_hot(&s->state[0],&s->c,l,&a);
            (void)rf_hot(&s->state[1],&s->c,r,&z);
            g = 1.f;
            b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
        }
        return 1;
    }
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        (void)rf_hot(&s->state[0],&s->c,l,&a);
        (void)rf_hot(&s->state[1],&s->c,r,&z);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

static void mono_state_reset(cp100fx_resonance_filter_mono_instance_t *s)
{
    s->sw.mix = 0.f;
    memset(&s->state,0,sizeof s->state);
    s->state.seed = 1;
}

static void mono_state_init(cp100fx_resonance_filter_mono_instance_t *s)
{
    cp100fx_resonance_filter_controls_t c;
    memset(s,0,sizeof *s);
    defaults(&c);
    mono_state_apply(s,&c);
    mono_state_reset(s);
}

static void mono_state_get_controls(const cp100fx_resonance_filter_mono_instance_t *s, cp100fx_resonance_filter_controls_t *c)
{
    c->c = s->c;
    c->rate = s->rate;
}

static void mono_state_apply(cp100fx_resonance_filter_mono_instance_t *s, const cp100fx_resonance_filter_controls_t *c)
{
    s->c = c->c;
    s->rate = c->rate;
}


static int mono_state_process(cp100fx_resonance_filter_mono_instance_t *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for (unsigned i=0u;i<frames;++i) {
            float l=left[i], wet=l, g;
            (void)rf_hot(&s->state,&s->c,l,&wet);
            g = 1.f;
            left[i] = fx_mix(l,wet,g);
        }
        return 1;
    }
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet=l, g;
        if (!fx_switch_active(&s->sw)) break;
        (void)rf_hot(&s->state,&s->c,l,&wet);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}

/* Native callbacks: control publication, bypass and unchanged-block fault handling. */
static int stereo_init(void *storage)
{
    cp100fx_resonance_filter_instance_t *ctx = (cp100fx_resonance_filter_instance_t *)storage;
    cp100fx_resonance_filter_controls_t initial;
    stereo_state_init(ctx);
    stereo_state_get_controls(ctx,&initial);
    ctx->snapshots[0] = initial;
    ctx->snapshots[1] = initial;
    ctx->generation = ctx->applied = ctx->enabled = ctx->fault = 0u;
    ctx->initialized = 1u;
    return 1;
}

static int stereo_reset(void *storage)
{
    cp100fx_resonance_filter_instance_t *ctx = (cp100fx_resonance_filter_instance_t *)storage;
    if (!ctx->initialized) return 0;
    stereo_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int stereo_needs_process(const void *storage)
{
    const cp100fx_resonance_filter_instance_t *ctx = (const cp100fx_resonance_filter_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int stereo_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_resonance_filter_instance_t *ctx = (cp100fx_resonance_filter_instance_t *)storage;
    unsigned int local, next;
    cp100fx_resonance_filter_controls_t prepared;
    if (!ctx->initialized) return 0;

    if (id == CP100FX_DSP_PARAM_ENABLE) {
        /* A faulted effect is already idle; allow explicit disable so
         * its slot can retire and reclaim storage, never re-enable it. */
        if (value > 1u || (value && ctx->fault)) return 0;
        ctx->enabled = value;
        return 1;
    }

    if (ctx->fault) return 0;
    if (id >= CP100FX_DSP_PARAM_FX_BASE && id < CP100FX_DSP_PARAM_FX_BASE + 32u)
        local = id - CP100FX_DSP_PARAM_FX_BASE;
    else if (id == CP100FX_DSP_PARAM_FX_TIME_MS) local = FX_TIME_MS;
    else if (id == CP100FX_DSP_PARAM_FX_FREQUENCY_HZ) local = FX_FREQUENCY_HZ;
    else return 0;

    next = ctx->generation + 1u;
    prepared = ctx->snapshots[ctx->generation & 1u];
    if (!prepare_controls(&prepared,local,value)) return 0;

    ctx->snapshots[next & 1u] = prepared;
    ctx->generation = next; /* publish last; slot writes are volatile */
    return 1;
}

static int stereo_process(void *storage, cp100fx_dsp_block_t *block)
{
    cp100fx_resonance_filter_instance_t *ctx = (cp100fx_resonance_filter_instance_t *)storage;
    unsigned int i, current;
    int result;
    float left[CP100FX_AUDIO_BLOCK_FRAMES];
    float right[CP100FX_AUDIO_BLOCK_FRAMES];


    if (!stereo_needs_process(ctx)) return 0;
    if (!block || !block->left ||
        !block->right || block->left == block->right ||

        !block->frames || block->frames > CP100FX_AUDIO_BLOCK_FRAMES) {
        ctx->fault = 1u;
        return -1;
    }

    current = ctx->generation;
    if (current != ctx->applied) {
        cp100fx_resonance_filter_controls_t controls = ctx->snapshots[current & 1u];
        stereo_state_apply(ctx,&controls);
        ctx->applied = current;
    }
    ctx->sw.enabled = ctx->enabled;

    for (i = 0u; i < block->frames; ++i) {
        left[i] = block->left[i];
        right[i] = block->right[i];

    }

    {
        fx_block work = {left,right,block->frames};
        result = stereo_state_process(ctx,work);
    }

    if (result < 0) { ctx->fault = 1u; return -1; }
    if (!result) return 0;

    for (i = 0u; i < block->frames; ++i) {
        if (!(left[i] >= -FLT_MAX && left[i] <= FLT_MAX
              && right[i] >= -FLT_MAX && right[i] <= FLT_MAX

              )) {
            ctx->fault = 1u;
            return -1;
        }
    }

    for (i = 0u; i < block->frames; ++i) {
        block->left[i] = left[i];
        block->right[i] = right[i];

    }
    return 1;
}

/* Separate compiled callbacks and context sizes; mono scratch is one plane. */
const cp100fx_dsp_ops_t cp100fx_resonance_filter_stereo = {
    CP100FX_FX_TYPE_RESONANCE_FILTER, CP100FX_DSP_STEREO, sizeof(cp100fx_resonance_filter_instance_t),
    stereo_init, stereo_reset, stereo_needs_process, stereo_process, stereo_parameter, 0
};

static int mono_init(void *storage)
{
    cp100fx_resonance_filter_mono_instance_t *ctx = (cp100fx_resonance_filter_mono_instance_t *)storage;
    cp100fx_resonance_filter_controls_t initial;
    mono_state_init(ctx);
    mono_state_get_controls(ctx,&initial);
    ctx->snapshots[0] = initial;
    ctx->snapshots[1] = initial;
    ctx->generation = ctx->applied = ctx->enabled = ctx->fault = 0u;
    ctx->initialized = 1u;
    return 1;
}

static int mono_reset(void *storage)
{
    cp100fx_resonance_filter_mono_instance_t *ctx = (cp100fx_resonance_filter_mono_instance_t *)storage;
    if (!ctx->initialized) return 0;
    mono_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int mono_needs_process(const void *storage)
{
    const cp100fx_resonance_filter_mono_instance_t *ctx = (const cp100fx_resonance_filter_mono_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int mono_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_resonance_filter_mono_instance_t *ctx = (cp100fx_resonance_filter_mono_instance_t *)storage;
    unsigned int local, next;
    cp100fx_resonance_filter_controls_t prepared;
    if (!ctx->initialized) return 0;

    if (id == CP100FX_DSP_PARAM_ENABLE) {
        /* A faulted effect is already idle; allow explicit disable so
         * its slot can retire and reclaim storage, never re-enable it. */
        if (value > 1u || (value && ctx->fault)) return 0;
        ctx->enabled = value;
        return 1;
    }

    if (ctx->fault) return 0;
    if (id >= CP100FX_DSP_PARAM_FX_BASE && id < CP100FX_DSP_PARAM_FX_BASE + 32u)
        local = id - CP100FX_DSP_PARAM_FX_BASE;
    else if (id == CP100FX_DSP_PARAM_FX_TIME_MS) local = FX_TIME_MS;
    else if (id == CP100FX_DSP_PARAM_FX_FREQUENCY_HZ) local = FX_FREQUENCY_HZ;
    else return 0;

    next = ctx->generation + 1u;
    prepared = ctx->snapshots[ctx->generation & 1u];
    if (!prepare_controls(&prepared,local,value)) return 0;

    ctx->snapshots[next & 1u] = prepared;
    ctx->generation = next; /* publish last; slot writes are volatile */
    return 1;
}

static int mono_process(void *storage, cp100fx_dsp_block_t *block)
{
    cp100fx_resonance_filter_mono_instance_t *ctx = (cp100fx_resonance_filter_mono_instance_t *)storage;
    unsigned int i, current;
    int result;
    float left[CP100FX_AUDIO_BLOCK_FRAMES];


    if (!mono_needs_process(ctx)) return 0;
    if (!block || !block->left ||
        block->right ||

        !block->frames || block->frames > CP100FX_AUDIO_BLOCK_FRAMES) {
        ctx->fault = 1u;
        return -1;
    }

    current = ctx->generation;
    if (current != ctx->applied) {
        cp100fx_resonance_filter_controls_t controls = ctx->snapshots[current & 1u];
        mono_state_apply(ctx,&controls);
        ctx->applied = current;
    }
    ctx->sw.enabled = ctx->enabled;

    for (i = 0u; i < block->frames; ++i) {
        left[i] = block->left[i];

    }

    result = mono_state_process(ctx,left,block->frames);

    if (result < 0) { ctx->fault = 1u; return -1; }
    if (!result) return 0;

    for (i = 0u; i < block->frames; ++i) {
        if (!(left[i] >= -FLT_MAX && left[i] <= FLT_MAX

              )) {
            ctx->fault = 1u;
            return -1;
        }
    }

    for (i = 0u; i < block->frames; ++i) {
        block->left[i] = left[i];

    }
    return 1;
}

/* Separate compiled callbacks and context sizes; mono scratch is one plane. */
const cp100fx_dsp_ops_t cp100fx_resonance_filter_mono = {
    CP100FX_FX_TYPE_RESONANCE_FILTER, CP100FX_DSP_MONO, sizeof(cp100fx_resonance_filter_mono_instance_t),
    mono_init, mono_reset, mono_needs_process, mono_process, mono_parameter, 0
};

