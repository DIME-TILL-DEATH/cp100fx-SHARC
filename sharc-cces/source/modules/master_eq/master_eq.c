#include "master_eq.h"
#include "../common/fx_filter_hot.h"
#include "../../config.h"
#include <float.h>
#include <string.h>

static inline float master_hot(legacy_master_state *s,const legacy_master_controls *c,float x)
{
    if(!c->enabled)return x;
    for(unsigned i=0u;i<3u;++i)x=cp100fx_df2_hot(&s->band[i],&c->band[i],x);
    return x;
}

#if CP100FX_EQ_ASM_PROBE
static void pack_cascade(cp100fx_eq_cascade_t *s,const cp100fx_master_eq_controls_t *c)
{
    float *p=cp100fx_eq_even(s->raw);
    for(unsigned i=0u;i<3u;++i,p+=CP100FX_EQ_SECTION_WORDS)cp100fx_eq_pack_df2(p,&c->band[i]);
}
#endif

static void stereo_state_get_controls(const cp100fx_master_eq_instance_t *s, cp100fx_master_eq_controls_t *c);
static int prepare_controls(cp100fx_master_eq_controls_t *c, unsigned parameter, unsigned value);
static void stereo_state_apply(cp100fx_master_eq_instance_t *s, const cp100fx_master_eq_controls_t *c);
static void stereo_state_init(cp100fx_master_eq_instance_t *s);
static void stereo_state_reset(cp100fx_master_eq_instance_t *s);
static int stereo_state_process(cp100fx_master_eq_instance_t *s,fx_block b);
static void mono_state_init(cp100fx_master_eq_mono_instance_t *s);
static void mono_state_reset(cp100fx_master_eq_mono_instance_t *s);
static void mono_state_get_controls(const cp100fx_master_eq_mono_instance_t *s, cp100fx_master_eq_controls_t *c);
static void mono_state_apply(cp100fx_master_eq_mono_instance_t *s, const cp100fx_master_eq_controls_t *c);
static int mono_state_process(cp100fx_master_eq_mono_instance_t *s, float *left, unsigned frames);

static void stereo_state_reset(cp100fx_master_eq_instance_t *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);
#if CP100FX_EQ_ASM_PROBE
    if(s->asm_candidate)cp100fx_eq_cascade_reset(&s->cascade,3u);
#endif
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
#if CP100FX_EQ_ASM_PROBE
    if(s->asm_candidate)pack_cascade(&s->cascade,c);
#endif
}


static int stereo_state_process(cp100fx_master_eq_instance_t *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
#if CP100FX_EQ_ASM_PROBE
    if(s->asm_candidate)return cp100fx_eq_cascade_process(&s->cascade,&s->sw,b.left,b.right,b.frames,0u,s->c.enabled);
#endif
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for(unsigned i=0;i<b.frames;i++){
            float l=b.left[i],r=b.right[i],a=l,z=r,g;
            a=master_hot(&s->state[0],&s->c,l);z=master_hot(&s->state[1],&s->c,r);
            g = 1.f;
            b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
        }
        return 1;
    }
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=master_hot(&s->state[0],&s->c,l);z=master_hot(&s->state[1],&s->c,r);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

static void mono_state_reset(cp100fx_master_eq_mono_instance_t *s)
{
    s->sw.mix = 0.f;
    memset(&s->state,0,sizeof s->state);
#if CP100FX_EQ_ASM_PROBE
    if(s->asm_candidate)cp100fx_eq_cascade_reset(&s->cascade,3u);
#endif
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
#if CP100FX_EQ_ASM_PROBE
    if(s->asm_candidate)pack_cascade(&s->cascade,c);
#endif
}


static int mono_state_process(cp100fx_master_eq_mono_instance_t *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
#if CP100FX_EQ_ASM_PROBE
    if(s->asm_candidate)return cp100fx_eq_cascade_process(&s->cascade,&s->sw,left,0,frames,0u,s->c.enabled);
#endif
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for (unsigned i=0u;i<frames;++i) {
            float l=left[i], wet, g;
            wet = master_hot(&s->state,&s->c,l);
            g = 1.f;
            left[i] = fx_mix(l,wet,g);
        }
        return 1;
    }
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = master_hot(&s->state,&s->c,l);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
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
#if CP100FX_EQ_ASM_PROBE
    if(ctx->asm_candidate==2u){
        result=cp100fx_eq_cascade_direct_stereo(&ctx->cascade,&ctx->sw,
            block->left,block->right,block->frames,0u,ctx->c.enabled);
        if(result<0)ctx->fault=1u;
        return result;
    }
#endif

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
const cp100fx_dsp_ops_t cp100fx_master_eq_mono = {
    CP100FX_FX_TYPE_MASTER_EQ, CP100FX_DSP_MONO, sizeof(cp100fx_master_eq_mono_instance_t),
    mono_init, mono_reset, mono_needs_process, mono_process, mono_parameter, 0
};


#if CP100FX_EQ_ASM_PROBE
static int stereo_asm_init(void *storage)
{
    cp100fx_master_eq_instance_t *s=storage;
    if(!stereo_init(storage))return 0;
    s->asm_candidate=1u;pack_cascade(&s->cascade,&s->c);return 1;
}
static int stereo_asm_direct_init(void *storage)
{
    cp100fx_master_eq_instance_t *s=storage;
    if(!stereo_asm_init(storage))return 0;
    s->asm_candidate=2u;
    return 1;
}
const cp100fx_dsp_ops_t cp100fx_master_eq_asm_direct_stereo={
    CP100FX_FX_TYPE_MASTER_EQ,CP100FX_DSP_STEREO,sizeof(cp100fx_master_eq_instance_t),
    stereo_asm_direct_init,stereo_reset,stereo_needs_process,stereo_process,stereo_parameter,0
};
static int mono_asm_init(void *storage)
{
    cp100fx_master_eq_mono_instance_t *s=storage;
    if(!mono_init(storage))return 0;
    s->asm_candidate=1u;pack_cascade(&s->cascade,&s->c);return 1;
}
const cp100fx_dsp_ops_t cp100fx_master_eq_asm_probe_stereo={
    CP100FX_FX_TYPE_MASTER_EQ,CP100FX_DSP_STEREO,sizeof(cp100fx_master_eq_instance_t),
    stereo_asm_init,stereo_reset,stereo_needs_process,stereo_process,stereo_parameter,0
};
const cp100fx_dsp_ops_t cp100fx_master_eq_asm_probe_mono={
    CP100FX_FX_TYPE_MASTER_EQ,CP100FX_DSP_MONO,sizeof(cp100fx_master_eq_mono_instance_t),
    mono_asm_init,mono_reset,mono_needs_process,mono_process,mono_parameter,0
};
#endif
