#include "master_eq.h"
#include "../common/fx_filter_hot.h"
#include "../../config.h"
#include <float.h>
#include <string.h>

static inline float master_hot(legacy_master_state *s,const legacy_master_controls *c,float x)
{
    if(!c->enabled)return x;
    x=cp100fx_df2_hot(&s->band[0],&c->band[0],x);
    x=cp100fx_df2_hot(&s->band[1],&c->band[1],x);
    x=cp100fx_df2_hot(&s->band[2],&c->band[2],x);
    return x;
}

/* Process paired channels at each section instead of traversing the same
 * coefficients twice. The dry value is retained for the legacy enable law. */
static inline void master_pair_hot(legacy_master_state *l,legacy_master_state *r,
    const legacy_master_controls *c,float *a,float *b)
{
    if(!c->enabled)return;
    cp100fx_df2_pair_hot(&l->band[0],&r->band[0],&c->band[0],a,b);
    cp100fx_df2_pair_hot(&l->band[1],&r->band[1],&c->band[1],a,b);
    cp100fx_df2_pair_hot(&l->band[2],&r->band[2],&c->band[2],a,b);
}

static void stereo_state_get_controls(const cp100fx_master_eq_instance_t *s, cp100fx_master_eq_controls_t *c);
static int prepare_controls(cp100fx_master_eq_controls_t *c, unsigned parameter, unsigned value);
static void stereo_state_apply(cp100fx_master_eq_instance_t *s, const cp100fx_master_eq_controls_t *c);
static void stereo_state_init(cp100fx_master_eq_instance_t *s);
static void stereo_state_reset(cp100fx_master_eq_instance_t *s);
static int stereo_state_process(cp100fx_master_eq_instance_t *s,const cp100fx_dsp_block_t *b,float *left,float *right);
static void mono_state_init(cp100fx_master_eq_mono_instance_t *s);
static void mono_state_reset(cp100fx_master_eq_mono_instance_t *s);
static void mono_state_get_controls(const cp100fx_master_eq_mono_instance_t *s, cp100fx_master_eq_controls_t *c);
static void mono_state_apply(cp100fx_master_eq_mono_instance_t *s, const cp100fx_master_eq_controls_t *c);
static int mono_state_process(cp100fx_master_eq_mono_instance_t *s,const float *input,float *left,unsigned frames);

static void stereo_state_reset(cp100fx_master_eq_instance_t *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);
}
static void stereo_state_init(cp100fx_master_eq_instance_t *s)
{
    memset(s,0,sizeof *s);
    (void)legacy_master_init(&s->c,1000.f);s->c.enabled=1;
    stereo_state_reset(s);
}
static void stereo_state_get_controls(const cp100fx_master_eq_instance_t *s, cp100fx_master_eq_controls_t *c)
{
    *c = s->c;
}

static int prepare_controls(cp100fx_master_eq_controls_t *c, unsigned p, unsigned v)
{
    if (p == FX_FREQUENCY_HZ) {
        if (!v || v >= 24000u) return 0;
        c->mid_hz = (float)v;
        legacy_master_recalc(c,1);
        return 1;
    }
    return p < 3u && v <= 127u && legacy_master_set(c,p==2u?11u:p+8u,(fx_u8)v);
}

static void stereo_state_apply(cp100fx_master_eq_instance_t *s, const cp100fx_master_eq_controls_t *c)
{
    s->c = *c;
}


static int stereo_state_process(cp100fx_master_eq_instance_t *s,const cp100fx_dsp_block_t *b,float *left,float *right)
{
    unsigned i=0u;
    if(!fx_switch_active(&s->sw))return 0;
    if(s->sw.enabled&&s->sw.mix==1.f){
        for(;i<b->frames;++i){
            float l=b->left[i],r=b->right[i],a=l,z=r;
            master_pair_hot(&s->state[0],&s->state[1],&s->c,&a,&z);
            left[i]=fx_mix(l,a,1.f);right[i]=fx_mix(r,z,1.f);
        }
        return 1;
    }
    for(;i<b->frames&&fx_switch_active(&s->sw);++i){
        float l=b->left[i],r=b->right[i],a=l,z=r;
        master_pair_hot(&s->state[0],&s->state[1],&s->c,&a,&z);
        float g=fx_switch_tick(&s->sw);
        left[i]=fx_mix(l,a,g);right[i]=fx_mix(r,z,g);
    }
    for(;i<b->frames;++i){left[i]=b->left[i];right[i]=b->right[i];}
    return 1;
}

static void mono_state_reset(cp100fx_master_eq_mono_instance_t *s)
{
    s->sw.mix = 0.f;
    memset(&s->state,0,sizeof s->state);
}

static void mono_state_init(cp100fx_master_eq_mono_instance_t *s)
{
    memset(s,0,sizeof *s);
    (void)legacy_master_init(&s->c,1000.f);
    s->c.enabled = 1;
    mono_state_reset(s);
}

static void mono_state_get_controls(const cp100fx_master_eq_mono_instance_t *s, cp100fx_master_eq_controls_t *c)
{
    *c = s->c;
}

static void mono_state_apply(cp100fx_master_eq_mono_instance_t *s, const cp100fx_master_eq_controls_t *c)
{
    s->c = *c;
}


static int mono_state_process(cp100fx_master_eq_mono_instance_t *s,const float *input,float *left,unsigned frames)
{
    unsigned i=0u;
    if(!fx_switch_active(&s->sw))return 0;
    if(s->sw.enabled&&s->sw.mix==1.f){
        for(;i<frames;++i){
            float l=input[i],wet=master_hot(&s->state,&s->c,l);
            left[i]=fx_mix(l,wet,1.f);
        }
        return 1;
    }
    for(;i<frames&&fx_switch_active(&s->sw);++i){
        float l=input[i],wet=master_hot(&s->state,&s->c,l);
        left[i]=fx_mix(l,wet,fx_switch_tick(&s->sw));
    }
    for(;i<frames;++i)left[i]=input[i];
    return 1;
}

/* Native callbacks: control publication, bypass and unchanged-block fault handling. */
static int stereo_init(void *storage)
{
    cp100fx_master_eq_instance_t *ctx = (cp100fx_master_eq_instance_t *)storage;
    cp100fx_master_eq_controls_t initial;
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
    cp100fx_master_eq_instance_t *ctx = (cp100fx_master_eq_instance_t *)storage;
    if (!ctx->initialized) return 0;
    stereo_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int stereo_needs_process(const void *storage)
{
    const cp100fx_master_eq_instance_t *ctx = (const cp100fx_master_eq_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int stereo_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_master_eq_instance_t *ctx = (cp100fx_master_eq_instance_t *)storage;
    unsigned int local, next;
    cp100fx_master_eq_controls_t prepared;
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
    cp100fx_master_eq_instance_t *ctx = (cp100fx_master_eq_instance_t *)storage;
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
        cp100fx_master_eq_controls_t controls = ctx->snapshots[current & 1u];
        stereo_state_apply(ctx,&controls);
        ctx->applied = current;
    }
    ctx->sw.enabled = ctx->enabled;

    result = stereo_state_process(ctx,block,left,right);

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
const cp100fx_dsp_ops_t cp100fx_master_eq_stereo = {
    CP100FX_FX_TYPE_MASTER_EQ, CP100FX_DSP_STEREO, sizeof(cp100fx_master_eq_instance_t),
    stereo_init, stereo_reset, stereo_needs_process, stereo_process, stereo_parameter, 0
};

static int mono_init(void *storage)
{
    cp100fx_master_eq_mono_instance_t *ctx = (cp100fx_master_eq_mono_instance_t *)storage;
    cp100fx_master_eq_controls_t initial;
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
    cp100fx_master_eq_mono_instance_t *ctx = (cp100fx_master_eq_mono_instance_t *)storage;
    if (!ctx->initialized) return 0;
    mono_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int mono_needs_process(const void *storage)
{
    const cp100fx_master_eq_mono_instance_t *ctx = (const cp100fx_master_eq_mono_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int mono_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_master_eq_mono_instance_t *ctx = (cp100fx_master_eq_mono_instance_t *)storage;
    unsigned int local, next;
    cp100fx_master_eq_controls_t prepared;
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
    cp100fx_master_eq_mono_instance_t *ctx = (cp100fx_master_eq_mono_instance_t *)storage;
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
        cp100fx_master_eq_controls_t controls = ctx->snapshots[current & 1u];
        mono_state_apply(ctx,&controls);
        ctx->applied = current;
    }
    ctx->sw.enabled = ctx->enabled;

    result = mono_state_process(ctx,block->left,left,block->frames);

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
const cp100fx_dsp_ops_t cp100fx_master_eq_mono = {
    CP100FX_FX_TYPE_MASTER_EQ, CP100FX_DSP_MONO, sizeof(cp100fx_master_eq_mono_instance_t),
    mono_init, mono_reset, mono_needs_process, mono_process, mono_parameter, 0
};

