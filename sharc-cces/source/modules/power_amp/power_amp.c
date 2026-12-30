#include "power_amp.h"
#include "../../config.h"
#include <float.h>
#include <string.h>

static void stereo_state_reset(cp100fx_power_amp_instance_t *s)
{
    s->sw.mix=0.f;
    memset(s->history,0,sizeof s->history);s->cursor[0]=s->cursor[1]=0;
}
static void stereo_state_init(cp100fx_power_amp_instance_t *s)
{
    memset(s,0,sizeof *s);
    (void)legacy_amp_set(&s->c,0,32);(void)legacy_amp_set(&s->c,2,80);s->c.flat=1;s->c.enabled=1;
    stereo_state_reset(s);
}

static int stereo_state_process(cp100fx_power_amp_instance_t *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_amp_clip(l*s->c.master)*s->c.level*s->c.compensation;
        z=legacy_amp_clip(r*s->c.master)*s->c.level*s->c.compensation;
        if(!s->c.flat){a=fx_fir(s->history[0],&s->cursor[0],s->taps,1024,a);z=fx_fir(s->history[1],&s->cursor[1],s->taps,1024,z);}
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}


static void stereo_state_get_controls(const cp100fx_power_amp_instance_t *s, cp100fx_power_amp_controls_t *c) {*c=s->c;}
static void stereo_state_apply(cp100fx_power_amp_instance_t *s, const cp100fx_power_amp_controls_t *c) {s->c=*c;}
static int prepare_controls(cp100fx_power_amp_controls_t *c,unsigned p,unsigned v)
{return v<=127u&&legacy_amp_set(c,p,(fx_u8)v);}

static void mono_state_reset(cp100fx_power_amp_mono_instance_t *s){s->sw.mix=0.f;memset(s->history,0,sizeof s->history);s->cursor=0;}
static void mono_state_init(cp100fx_power_amp_mono_instance_t *s){memset(s,0,sizeof *s);(void)legacy_amp_set(&s->c,0,32);(void)legacy_amp_set(&s->c,2,80);s->c.flat=1;s->c.enabled=1;mono_state_reset(s);}
static int mono_state_process(cp100fx_power_amp_mono_instance_t *s,float *left,unsigned frames)
{
    if(!left||!frames)return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0u;i<frames;++i){
        float l=left[i],wet,g;
        if(!fx_switch_active(&s->sw))break;
        wet=legacy_amp_clip(l*s->c.master)*s->c.level*s->c.compensation;
        if(!s->c.flat)wet=fx_fir(s->history,&s->cursor,s->taps,1024,wet);
        g=fx_switch_tick(&s->sw);
        left[i]=fx_mix(l,wet,g);
    }
    return 1;
}
static void mono_state_get_controls(const cp100fx_power_amp_mono_instance_t *s, cp100fx_power_amp_controls_t *c){*c=s->c;}
static void mono_state_apply(cp100fx_power_amp_mono_instance_t *s,const cp100fx_power_amp_controls_t *c){s->c=*c;}

/* Native callbacks: control publication, bypass and unchanged-block fault handling. */
static int stereo_init(void *storage)
{
    cp100fx_power_amp_instance_t *ctx = (cp100fx_power_amp_instance_t *)storage;
    cp100fx_power_amp_controls_t initial;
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
    cp100fx_power_amp_instance_t *ctx = (cp100fx_power_amp_instance_t *)storage;
    if (!ctx->initialized) return 0;
    stereo_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int stereo_needs_process(const void *storage)
{
    const cp100fx_power_amp_instance_t *ctx = (const cp100fx_power_amp_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int stereo_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_power_amp_instance_t *ctx = (cp100fx_power_amp_instance_t *)storage;
    unsigned int local, next;
    cp100fx_power_amp_controls_t prepared;
    if (!ctx->initialized) return 0;

    if (id == CP100FX_DSP_PARAM_ENABLE) {
        /* A faulted effect is already idle; allow explicit disable so
         * its slot can retire and reclaim storage, never re-enable it. */
        if (value > 1u || (value && ctx->fault)) return 0;
        /* Fully idle: the ISR cannot touch history until enable publication. */
        if(value&&!ctx->enabled&&ctx->sw.mix==0.f)stereo_state_reset(ctx);
        ctx->enabled = value;
        return 1;
    }

    if (ctx->fault) return 0;
    if(id==CP100FX_DSP_PARAM_FX_TYPE){
        /* Bank selection/reset exclusively in foreground, after fade-out. */
        if(ctx->enabled||ctx->sw.mix>0.f||value>22u)return 0;
        prepared=ctx->snapshots[ctx->generation&1u];
        if(!legacy_amp_select_builtin(ctx->taps,value,&prepared.flat))return 0;
        stereo_state_reset(ctx);
        next=ctx->generation+1u;
        ctx->snapshots[next&1u]=prepared;
        ctx->generation=next;
        return 1;
    }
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
    cp100fx_power_amp_instance_t *ctx = (cp100fx_power_amp_instance_t *)storage;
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
        cp100fx_power_amp_controls_t controls = ctx->snapshots[current & 1u];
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
const cp100fx_dsp_ops_t cp100fx_power_amp_stereo = {
    CP100FX_FX_TYPE_POWER_AMP, CP100FX_DSP_STEREO, sizeof(cp100fx_power_amp_instance_t),
    stereo_init, stereo_reset, stereo_needs_process, stereo_process, stereo_parameter, 0
};

static int mono_init(void *storage)
{
    cp100fx_power_amp_mono_instance_t *ctx = (cp100fx_power_amp_mono_instance_t *)storage;
    cp100fx_power_amp_controls_t initial;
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
    cp100fx_power_amp_mono_instance_t *ctx = (cp100fx_power_amp_mono_instance_t *)storage;
    if (!ctx->initialized) return 0;
    mono_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int mono_needs_process(const void *storage)
{
    const cp100fx_power_amp_mono_instance_t *ctx = (const cp100fx_power_amp_mono_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int mono_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_power_amp_mono_instance_t *ctx = (cp100fx_power_amp_mono_instance_t *)storage;
    unsigned int local, next;
    cp100fx_power_amp_controls_t prepared;
    if (!ctx->initialized) return 0;

    if (id == CP100FX_DSP_PARAM_ENABLE) {
        /* A faulted effect is already idle; allow explicit disable so
         * its slot can retire and reclaim storage, never re-enable it. */
        if (value > 1u || (value && ctx->fault)) return 0;
        /* Fully idle: the ISR cannot touch history until enable publication. */
        if(value&&!ctx->enabled&&ctx->sw.mix==0.f)mono_state_reset(ctx);
        ctx->enabled = value;
        return 1;
    }

    if (ctx->fault) return 0;
    if(id==CP100FX_DSP_PARAM_FX_TYPE){
        /* Bank selection/reset exclusively in foreground, after fade-out. */
        if(ctx->enabled||ctx->sw.mix>0.f||value>22u)return 0;
        prepared=ctx->snapshots[ctx->generation&1u];
        if(!legacy_amp_select_builtin(ctx->taps,value,&prepared.flat))return 0;
        mono_state_reset(ctx);
        next=ctx->generation+1u;
        ctx->snapshots[next&1u]=prepared;
        ctx->generation=next;
        return 1;
    }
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
    cp100fx_power_amp_mono_instance_t *ctx = (cp100fx_power_amp_mono_instance_t *)storage;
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
        cp100fx_power_amp_controls_t controls = ctx->snapshots[current & 1u];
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
const cp100fx_dsp_ops_t cp100fx_power_amp_mono = {
    CP100FX_FX_TYPE_POWER_AMP, CP100FX_DSP_MONO, sizeof(cp100fx_power_amp_mono_instance_t),
    mono_init, mono_reset, mono_needs_process, mono_process, mono_parameter, 0
};

