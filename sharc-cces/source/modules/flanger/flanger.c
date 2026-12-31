#include "flanger.h"
#include "../common/fx_filter_hot.h"
#include "../../config.h"
#include <float.h>
#include <string.h>

/* Native per-sample helpers. Keep original arithmetic and ramp rules;
 * no change to control preparation or reference kernels. */
static inline float hot_phase(float phase,float step)
{
    phase+=step;
    return phase>1.f?0.f:phase;
}
static inline float hot_triangle(float phase)
{
    float t=2.f*phase;
    return t<1.f?t:2.f-t;
}
static inline float hot_ramp(float g,int enabled)
{
    if(enabled){if(g<1.f)g+=.01f;}
    else{if(g>0.f)g-=.01f;if(g<0.f)g=0.f;}
    return g;
}
static inline float flanger_hot(legacy_flanger_port *p,float x,const float *table)
{
    legacy_flanger_state *s=&p->dsp;
    const legacy_flanger_controls *c=&p->c;
    float in=cp100fx_first_order_hot(&s->hpf,&c->hp,x);
    s->phase=hot_phase(s->phase,c->step);
    s->ring[s->cursor]=in+s->feedback_sample*c->feedback;
    unsigned index=(unsigned)(65535.f*s->phase);
    float lfo=c->sine?(table?table[index]:legacy_lfo_normalized(index)):hot_triangle(s->phase);
    float offset=lfo*c->width;
    unsigned n=(unsigned)offset;
    float frac=offset-(float)n;
    unsigned i=(s->cursor+n+c->delay)&2047u;
    s->feedback_sample=s->ring[i]*(1.f-frac)+s->ring[(i+1u)&2047u]*frac;
    s->cursor=(s->cursor-1u)&2047u;
    float y=c->enabled?x*c->dry+s->feedback_sample*c->wet*s->ramp:x;
    s->ramp=hot_ramp(s->ramp,c->enabled);
    return y;
}

static void stereo_state_get_controls(const cp100fx_flanger_instance_t *s, cp100fx_flanger_controls_t *c);
static int prepare_controls(cp100fx_flanger_controls_t *c, unsigned parameter, unsigned value);
static void stereo_state_apply(cp100fx_flanger_instance_t *s, const cp100fx_flanger_controls_t *c);
static void stereo_state_init(cp100fx_flanger_instance_t *s);
static void stereo_state_reset(cp100fx_flanger_instance_t *s);
static int stereo_state_process(cp100fx_flanger_instance_t *s,fx_block b);
static void mono_state_init(cp100fx_flanger_mono_instance_t *s);
static void mono_state_reset(cp100fx_flanger_mono_instance_t *s);
static void mono_state_get_controls(const cp100fx_flanger_mono_instance_t *s, cp100fx_flanger_controls_t *c);
static void mono_state_apply(cp100fx_flanger_mono_instance_t *s, const cp100fx_flanger_controls_t *c);
static int mono_state_process(cp100fx_flanger_mono_instance_t *s, float *left, unsigned frames);

static void defaults(cp100fx_flanger_controls_t *c)
{
    const fx_u8 defaults[7]={32,1,48,48,24,32,0};
    *c = (cp100fx_flanger_controls_t){0};
    for (unsigned i=0;i<7;i++) (void)legacy_flanger_controls_set(c,i,defaults[i]);
    c->enabled = 1;
}

static void stereo_state_reset(cp100fx_flanger_instance_t *s)
{
    s->sw.mix=0.f;
    for(unsigned c=0;c<2;c++){memset(&s->channel[c].dsp,0,sizeof s->channel[c].dsp);s->channel[c].dsp.ramp=1.f;}
}
static void stereo_state_init(cp100fx_flanger_instance_t *s)
{
    memset(s,0,sizeof *s);
    cp100fx_flanger_controls_t c;
    defaults(&c);
    stereo_state_apply(s,&c);
    stereo_state_reset(s);
}
static void stereo_state_get_controls(const cp100fx_flanger_instance_t *s, cp100fx_flanger_controls_t *c)
{
    *c = s->channel[0].c;
}

static int prepare_controls(cp100fx_flanger_controls_t *c, unsigned p, unsigned v)
{
    return p <= 6u && v <= 127u && legacy_flanger_controls_set(c,p,(fx_u8)v);
}

static void stereo_state_apply(cp100fx_flanger_instance_t *s, const cp100fx_flanger_controls_t *c)
{
    s->channel[0].c = s->channel[1].c = *c;
}


static int stereo_state_process(cp100fx_flanger_instance_t *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for(unsigned i=0;i<b.frames;i++){
            float l=b.left[i],r=b.right[i],a=l,z=r,g;
            a=flanger_hot(&s->channel[0],l,0);
            z=flanger_hot(&s->channel[1],r,0);
            g = 1.f;
            b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
        }
        return 1;
    }
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=flanger_hot(&s->channel[0],l,0);
        z=flanger_hot(&s->channel[1],r,0);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

#if CP100FX_MOD_SHARED_PROBE
/* Both phases (and FL cursors) start equal and advance together. Audio
 * history, feedback and ramp remain independent. No extra state or SRAM. */
static inline void shared_sample(cp100fx_flanger_instance_t *s,float l,float r,float *left,float *right)
{
    const legacy_flanger_controls *c=&s->channel[0].c;
    legacy_flanger_state *a=&s->channel[0].dsp,*b=&s->channel[1].dsp;
    float phase=hot_phase(a->phase,c->step);
    a->phase=b->phase=phase;
    unsigned cursor=a->cursor;
    a->ring[cursor]=cp100fx_first_order_hot(&a->hpf,&c->hp,l)+a->feedback_sample*c->feedback;
    b->ring[cursor]=cp100fx_first_order_hot(&b->hpf,&c->hp,r)+b->feedback_sample*c->feedback;
    unsigned index=(unsigned)(65535.f*phase);
    float lfo=c->sine?legacy_lfo_normalized(index):hot_triangle(phase);
    float offset=lfo*c->width;
    unsigned n=(unsigned)offset;
    float frac=offset-(float)n;
    unsigned i=(cursor+n+c->delay)&2047u,j=(i+1u)&2047u;
    a->feedback_sample=a->ring[i]*(1.f-frac)+a->ring[j]*frac;
    b->feedback_sample=b->ring[i]*(1.f-frac)+b->ring[j]*frac;
    a->cursor=b->cursor=(cursor-1u)&2047u;
    *left=c->enabled?l*c->dry+a->feedback_sample*c->wet*a->ramp:l;
    *right=c->enabled?r*c->dry+b->feedback_sample*c->wet*b->ramp:r;
    a->ramp=hot_ramp(a->ramp,c->enabled);b->ramp=hot_ramp(b->ramp,c->enabled);
}
static int stereo_shared_state_process(cp100fx_flanger_instance_t *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    if(s->channel[0].dsp.phase!=s->channel[1].dsp.phase||s->channel[0].dsp.cursor!=s->channel[1].dsp.cursor)
        return stereo_state_process(s,b);
    if(s->sw.enabled&&s->sw.mix==1.f){
        for(unsigned i=0u;i<b.frames;++i){
            float l=b.left[i],r=b.right[i],a,z;
            shared_sample(s,l,r,&a,&z);
            b.left[i]=fx_mix(l,a,1.f);b.right[i]=fx_mix(r,z,1.f);
        }
    }else{
        for(unsigned i=0u;i<b.frames;++i){
            if(!fx_switch_active(&s->sw))break;
            float l=b.left[i],r=b.right[i],a,z;
            shared_sample(s,l,r,&a,&z);
            float g=fx_switch_tick(&s->sw);
            b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
        }
    }
    return 1;
}
#endif

static void mono_state_reset(cp100fx_flanger_mono_instance_t *s)
{
    s->sw.mix = 0.f;
    memset(&s->channel.dsp,0,sizeof s->channel.dsp);
    s->channel.dsp.ramp = 1.f;
}

static void mono_state_init(cp100fx_flanger_mono_instance_t *s)
{
    memset(s,0,sizeof *s);
    defaults(&s->channel.c);
    mono_state_reset(s);
}

static void mono_state_get_controls(const cp100fx_flanger_mono_instance_t *s, cp100fx_flanger_controls_t *c)
{
    *c = s->channel.c;
}

static void mono_state_apply(cp100fx_flanger_mono_instance_t *s, const cp100fx_flanger_controls_t *c)
{
    s->channel.c = *c;
}


static int mono_state_process(cp100fx_flanger_mono_instance_t *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for (unsigned i=0u;i<frames;++i) {
            float l=left[i], wet, g;
            wet = flanger_hot(&s->channel,l,0);
            g = 1.f;
            left[i] = fx_mix(l,wet,g);
        }
        return 1;
    }
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = flanger_hot(&s->channel,l,0);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}

/* Native callbacks: control publication, bypass and unchanged-block fault handling. */
static int stereo_init(void *storage)
{
    cp100fx_flanger_instance_t *ctx = (cp100fx_flanger_instance_t *)storage;
    cp100fx_flanger_controls_t initial;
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
    cp100fx_flanger_instance_t *ctx = (cp100fx_flanger_instance_t *)storage;
    if (!ctx->initialized) return 0;
    stereo_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int stereo_needs_process(const void *storage)
{
    const cp100fx_flanger_instance_t *ctx = (const cp100fx_flanger_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int stereo_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_flanger_instance_t *ctx = (cp100fx_flanger_instance_t *)storage;
    unsigned int local, next;
    cp100fx_flanger_controls_t prepared;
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
    cp100fx_flanger_instance_t *ctx = (cp100fx_flanger_instance_t *)storage;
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
        cp100fx_flanger_controls_t controls = ctx->snapshots[current & 1u];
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

#if CP100FX_MOD_SHARED_PROBE
static int stereo_shared_process(void *storage, cp100fx_dsp_block_t *block)
{
    cp100fx_flanger_instance_t *ctx = (cp100fx_flanger_instance_t *)storage;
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
        cp100fx_flanger_controls_t controls = ctx->snapshots[current & 1u];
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
        result = stereo_shared_state_process(ctx,work);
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

const cp100fx_dsp_ops_t cp100fx_flanger_shared_stereo={
    CP100FX_FX_TYPE_FLANGER,CP100FX_DSP_STEREO,sizeof(cp100fx_flanger_instance_t),
    stereo_init,stereo_reset,stereo_needs_process,stereo_shared_process,stereo_parameter,0
};
#endif

/* Separate compiled callbacks and context sizes; mono scratch is one plane. */
const cp100fx_dsp_ops_t cp100fx_flanger_stereo = {
    CP100FX_FX_TYPE_FLANGER, CP100FX_DSP_STEREO, sizeof(cp100fx_flanger_instance_t),
    stereo_init, stereo_reset, stereo_needs_process, stereo_process, stereo_parameter, 0
};

static int mono_init(void *storage)
{
    cp100fx_flanger_mono_instance_t *ctx = (cp100fx_flanger_mono_instance_t *)storage;
    cp100fx_flanger_controls_t initial;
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
    cp100fx_flanger_mono_instance_t *ctx = (cp100fx_flanger_mono_instance_t *)storage;
    if (!ctx->initialized) return 0;
    mono_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int mono_needs_process(const void *storage)
{
    const cp100fx_flanger_mono_instance_t *ctx = (const cp100fx_flanger_mono_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int mono_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_flanger_mono_instance_t *ctx = (cp100fx_flanger_mono_instance_t *)storage;
    unsigned int local, next;
    cp100fx_flanger_controls_t prepared;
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
    cp100fx_flanger_mono_instance_t *ctx = (cp100fx_flanger_mono_instance_t *)storage;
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
        cp100fx_flanger_controls_t controls = ctx->snapshots[current & 1u];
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
const cp100fx_dsp_ops_t cp100fx_flanger_mono = {
    CP100FX_FX_TYPE_FLANGER, CP100FX_DSP_MONO, sizeof(cp100fx_flanger_mono_instance_t),
    mono_init, mono_reset, mono_needs_process, mono_process, mono_parameter, 0
};

