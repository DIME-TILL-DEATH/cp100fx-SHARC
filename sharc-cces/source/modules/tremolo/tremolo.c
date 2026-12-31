#include "tremolo.h"
#include "../common/legacy_dsp_utils.h"
#include "../../config.h"
#include <float.h>
#include <string.h>

/* Linked mode never consumes the B waveform in the reference. Keep phase B
 * and independent gain smoothing; only the unused diagnostic wave B is
 * mirrored from A. Stereo mode recomputes both waves on its next sample.
 * Sine division stays exact. Saw power is a separately qualified opt-in
 * approximation in TestBench only; default production uses original powf. */
#if CP100FX_TREMOLO_FAST_SAW
#define SAW_PTR(s) (&(s)->saw)
#else
#define SAW_PTR(s) ((const cp100fx_tremolo_saw_t *)0)
#endif
#if CP100FX_TREMOLO_SINE_PROBE
#define FAST_SINE(s) ((s)->fast_sine)
#else
#define FAST_SINE(s) 0u
#endif
static inline float hot_legacy_tremolo_sine(float p,float shape,const float *bipolar,unsigned fast)
{
    unsigned index=(unsigned)(65535.0f*p);
#if CP100FX_TREMOLO_SINE_PROBE
    if(fast&&!bipolar)return cp100fx_tremolo_sine_fast(index,shape);
#else
    (void)fast;
#endif
    float v=bipolar?bipolar[index]:legacy_lfo_bipolar(index);
    return .5f*(1.0f+(1.0f+shape)*(v/(shape+fabsf(v))));
}

static inline float hot_legacy_tremolo_smooth(float g,float target)
{
    /* Both gains and targets are finite by control/phase construction. */
    if(g<target){float next=g+.01f;return target<next?target:next;}
    if(g>target){float next=g-.01f;return target>next?target:next;}
    return g;
}

static inline float hot_saw_exponent(float m)
{
    return m<.5f?1.0f-1.5f*m:1.0f-1.5f*(m-.5f);
}

static inline float hot_saw_wave(float p,float m,float exponent,const cp100fx_tremolo_saw_t *saw)
{
#if CP100FX_TREMOLO_FAST_SAW
    (void)exponent;
    return cp100fx_tremolo_saw_eval(saw,m<.5f?1-p:p);
#else
    (void)saw;
    return powf(m<.5f?1-p:p,exponent);
#endif
}

static inline void hot_legacy_tremolo_tick(legacy_tremolo_state *s,const float *bipolar,const cp100fx_tremolo_saw_t *saw,unsigned fast)
{
    s->phase+=s->step;if(s->phase>1)s->phase=0;
    s->phase_b=s->phase+.5f;if(s->phase_b>1)s->phase_b-=1;
    float p=s->phase,q=s->phase_b;
    if(s->type==0){
        s->wave.a=hot_legacy_tremolo_sine(p,s->mod.shaping,bipolar,fast);
        s->wave.b=s->stereo?hot_legacy_tremolo_sine(q,s->mod.shaping,bipolar,fast):s->wave.a;
    }else if(s->type==1){
        s->wave.a=p>=s->mod.threshold;s->wave.b=s->stereo?(q>=s->mod.threshold):s->wave.a;
    }else{
        float m=s->mod.normalized;
        float exponent=hot_saw_exponent(m);
        s->wave.a=hot_saw_wave(p,m,exponent,saw);s->wave.b=s->stereo?hot_saw_wave(q,m,exponent,saw):s->wave.a;
    }
    s->target.a=1.5f-s->depth*s->wave.a;
    s->target.b=1.5f-s->depth*s->wave.b;
    if(!s->enabled){s->gain=(legacy_tremolo_pair){1,1};return;}
    if(!s->stereo)s->target.b=s->target.a;
    s->gain.a=hot_legacy_tremolo_smooth(s->gain.a,s->target.a);
    s->gain.b=hot_legacy_tremolo_smooth(s->gain.b,s->target.b);
}

static inline legacy_tremolo_pair hot_legacy_tremolo_process(legacy_tremolo_state *s,legacy_tremolo_pair in,const float *bipolar,const cp100fx_tremolo_saw_t *saw,unsigned fast)
{
    if(s->enabled)hot_legacy_tremolo_tick(s,bipolar,saw,fast);
    else s->gain=(legacy_tremolo_pair){1,1};
    return (legacy_tremolo_pair){in.a*s->gain.a,in.b*s->gain.b};
}

static inline float hot_legacy_tremolo_tick_mono(float *phase,float *gain,float step,float depth,
    legacy_tremolo_modulation mod,unsigned type,float in,const float *bipolar,const cp100fx_tremolo_saw_t *saw,unsigned fast)
{
    float p=*phase+step, wave;
    if(p>1)p=0;
    *phase=p;
    if(type==0)wave=hot_legacy_tremolo_sine(p,mod.shaping,bipolar,fast);
    else if(type==1)wave=p>=mod.threshold;
    else wave=hot_saw_wave(p,mod.normalized,hot_saw_exponent(mod.normalized),saw);
    *gain=hot_legacy_tremolo_smooth(*gain,1.5f-depth*wave);
    return in*(*gain);
}

static void stereo_state_get_controls(const cp100fx_tremolo_instance_t *s, cp100fx_tremolo_controls_t *c);
static int prepare_controls(cp100fx_tremolo_controls_t *c, unsigned parameter, unsigned value);
static void stereo_state_apply(cp100fx_tremolo_instance_t *s, const cp100fx_tremolo_controls_t *c);
static void stereo_state_init(cp100fx_tremolo_instance_t *s);
static void stereo_state_reset(cp100fx_tremolo_instance_t *s);
static int stereo_state_process(cp100fx_tremolo_instance_t *s,fx_block b);
static void mono_state_init(cp100fx_tremolo_mono_instance_t *s);
static void mono_state_reset(cp100fx_tremolo_mono_instance_t *s);
static void mono_state_get_controls(const cp100fx_tremolo_mono_instance_t *s, cp100fx_tremolo_controls_t *c);
static void mono_state_apply(cp100fx_tremolo_mono_instance_t *s, const cp100fx_tremolo_controls_t *c);
static int mono_state_process(cp100fx_tremolo_mono_instance_t *s, float *left, unsigned frames);

static void defaults(cp100fx_tremolo_controls_t *c)
{
    *c = (cp100fx_tremolo_controls_t){0};
    c->step = .00001f;
    c->mod.shaping = .01f;
    (void)prepare_controls(c,0u,48u);
    (void)prepare_controls(c,1u,48u);
    (void)prepare_controls(c,2u,48u);
}

static void stereo_state_reset(cp100fx_tremolo_instance_t *s)
{
    s->sw.mix=0.f;
    s->state.phase=s->state.phase_b=0;s->state.gain=s->state.target=(legacy_tremolo_pair){1,1};s->state.wave=(legacy_tremolo_pair){0,0};
}
static void stereo_state_init(cp100fx_tremolo_instance_t *s)
{
    memset(s,0,sizeof *s);
    cp100fx_tremolo_controls_t c;
    legacy_tremolo_init(&s->state);
    defaults(&c);
    stereo_state_apply(s,&c);
    s->state.enabled=1;
    stereo_state_reset(s);
}
static void stereo_state_get_controls(const cp100fx_tremolo_instance_t *s, cp100fx_tremolo_controls_t *c)
{
    c->step = s->state.step;
    c->depth = s->state.depth;
    c->mod = s->state.mod;
    c->time_ms = s->state.time_ms;
    c->type = s->state.type;
    c->stereo = s->state.stereo;
    c->rate = s->rate;
#if CP100FX_TREMOLO_FAST_SAW
    c->saw=s->saw;
#endif
}

static int prepare_controls(cp100fx_tremolo_controls_t *c, unsigned p, unsigned v)
{
    /* The small legacy setter accepts a state, but touches only controls.
     * Never copy audio phase, gain, or wave state from the real instance. */
    legacy_tremolo_state temp = {0};
    temp.step = c->step;
    temp.depth = c->depth;
    temp.mod = c->mod;
    temp.time_ms = c->time_ms;
    temp.type = c->type;
    temp.stereo = c->stereo;
    if (p == FX_TIME_MS) {
        if (v > 65535u) return 0;
        temp.time_ms = (fx_u16)v;
        temp.step = v ? legacy_tremolo_time_step((fx_u16)v) : legacy_tremolo_rate_step((fx_u8)c->rate);
    } else {
        if (p > 6u || p == 4u || p == 5u || v > 127u ||
            !legacy_tremolo_set(&temp,p,(fx_u8)v)) return 0;
        if (p == 1u) {
            c->rate = v;
            if (temp.time_ms) temp.step = legacy_tremolo_time_step(temp.time_ms);
        }
    }
    c->step = temp.step;
    c->depth = temp.depth;
    c->mod = temp.mod;
    c->time_ms = temp.time_ms;
    c->type = temp.type;
    c->stereo = temp.stereo;
#if CP100FX_TREMOLO_FAST_SAW
    if(p==2u)cp100fx_tremolo_saw_prepare(&c->saw,hot_saw_exponent(c->mod.normalized));
#endif
    return 1;
}

static void stereo_state_apply(cp100fx_tremolo_instance_t *s, const cp100fx_tremolo_controls_t *c)
{
    s->state.step = c->step;
    s->state.depth = c->depth;
    s->state.mod = c->mod;
    s->state.time_ms = c->time_ms;
    s->state.type = c->type;
    s->state.stereo = c->stereo;
    s->rate = c->rate;
#if CP100FX_TREMOLO_FAST_SAW
    s->saw=c->saw;
#endif
}


#if CP100FX_TREMOLO_CONTROL_PROBE
static int stereo_control_steady(cp100fx_tremolo_instance_t *s,fx_block b)
{
    legacy_tremolo_state *t=&s->state;
    for(unsigned i=0u;i<b.frames;){
        float p=cp100fx_tremolo_phase_next(t->phase,t->step),a,da,z,dz;
        unsigned n=cp100fx_tremolo_segment(t->type,p,t->step,b.frames-i,t->stereo,t->mod,&s->saw,&a,&da,&z,&dz);
        for(unsigned j=0u;j<n;++j,++i){
            t->phase=p;t->phase_b=cp100fx_tremolo_phase_b(p);
            t->wave=(legacy_tremolo_pair){a,z};
            t->target=(legacy_tremolo_pair){1.5f-t->depth*a,1.5f-t->depth*z};
            t->gain.a=hot_legacy_tremolo_smooth(t->gain.a,t->target.a);
            t->gain.b=hot_legacy_tremolo_smooth(t->gain.b,t->target.b);
            float l=b.left[i],r=b.right[i];
            b.left[i]=fx_mix(l,l*t->gain.a,1.f);b.right[i]=fx_mix(r,r*t->gain.b,1.f);
            p=cp100fx_tremolo_phase_next(p,t->step);a+=da;z+=dz;
        }
    }
    return 1;
}
static int mono_control_steady(cp100fx_tremolo_mono_instance_t *s,float *left,unsigned frames)
{
    for(unsigned i=0u;i<frames;){
        float p=cp100fx_tremolo_phase_next(s->phase,s->c.step),a,da,z,dz;
        unsigned n=cp100fx_tremolo_segment(s->c.type,p,s->c.step,frames-i,0,s->c.mod,&s->c.saw,&a,&da,&z,&dz);
        for(unsigned j=0u;j<n;++j,++i){
            s->phase=p;s->gain=hot_legacy_tremolo_smooth(s->gain,1.5f-s->c.depth*a);
            float l=left[i];left[i]=fx_mix(l,l*s->gain,1.f);
            p=cp100fx_tremolo_phase_next(p,s->c.step);a+=da;
        }
    }
    return 1;
}
#endif
static int stereo_state_process(cp100fx_tremolo_instance_t *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
#if CP100FX_TREMOLO_CONTROL_PROBE
    if(s->fast_sine==2u&&s->sw.enabled&&s->sw.mix==1.f&&s->state.enabled&&s->state.type!=1u)
        return stereo_control_steady(s,b);
#endif
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for(unsigned i=0;i<b.frames;i++){
            float l=b.left[i],r=b.right[i],a=l,z=r,g;
            legacy_tremolo_pair y=hot_legacy_tremolo_process(&s->state,(legacy_tremolo_pair){l,r},0,SAW_PTR(s),FAST_SINE(s));a=y.a;z=y.b;
            g = 1.f;
            b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
        }
        return 1;
    }
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        legacy_tremolo_pair y=hot_legacy_tremolo_process(&s->state,(legacy_tremolo_pair){l,r},0,SAW_PTR(s),FAST_SINE(s));a=y.a;z=y.b;
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

static void mono_state_reset(cp100fx_tremolo_mono_instance_t *s)
{
    s->sw.mix = 0.f;
    s->phase = 0.f;
    s->gain = 1.f;
}

static void mono_state_init(cp100fx_tremolo_mono_instance_t *s)
{
    memset(s,0,sizeof *s);
    defaults(&s->c);
    mono_state_reset(s);
}

static void mono_state_get_controls(const cp100fx_tremolo_mono_instance_t *s, cp100fx_tremolo_controls_t *c)
{
    *c = s->c;
}

static void mono_state_apply(cp100fx_tremolo_mono_instance_t *s, const cp100fx_tremolo_controls_t *c)
{
    s->c = *c; /* stereo flag is accepted but has no mono effect */
}


static int mono_state_process(cp100fx_tremolo_mono_instance_t *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
#if CP100FX_TREMOLO_CONTROL_PROBE
    if(s->fast_sine==2u&&s->sw.enabled&&s->sw.mix==1.f&&s->c.type!=1u)
        return mono_control_steady(s,left,frames);
#endif
    /* The callback latches enable once per block. A settled unity
     * ramp cannot change until the next block; keep the exact mix expression. */
    if (s->sw.enabled && s->sw.mix == 1.f) {
        for (unsigned i=0u;i<frames;++i) {
            float l=left[i], wet, g;
            wet = hot_legacy_tremolo_tick_mono(&s->phase,&s->gain,s->c.step,s->c.depth,s->c.mod,s->c.type,l,0,SAW_PTR(&s->c),FAST_SINE(s));
            g = 1.f;
            left[i] = fx_mix(l,wet,g);
        }
        return 1;
    }
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = hot_legacy_tremolo_tick_mono(&s->phase,&s->gain,s->c.step,s->c.depth,s->c.mod,s->c.type,l,0,SAW_PTR(&s->c),FAST_SINE(s));
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}

/* Native callbacks: control publication, bypass and unchanged-block fault handling. */
static int stereo_init(void *storage)
{
    cp100fx_tremolo_instance_t *ctx = (cp100fx_tremolo_instance_t *)storage;
    cp100fx_tremolo_controls_t initial;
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
    cp100fx_tremolo_instance_t *ctx = (cp100fx_tremolo_instance_t *)storage;
    if (!ctx->initialized) return 0;
    stereo_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int stereo_needs_process(const void *storage)
{
    const cp100fx_tremolo_instance_t *ctx = (const cp100fx_tremolo_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int stereo_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_tremolo_instance_t *ctx = (cp100fx_tremolo_instance_t *)storage;
    unsigned int local, next;
    cp100fx_tremolo_controls_t prepared;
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
    cp100fx_tremolo_instance_t *ctx = (cp100fx_tremolo_instance_t *)storage;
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
        cp100fx_tremolo_controls_t controls = ctx->snapshots[current & 1u];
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
const cp100fx_dsp_ops_t cp100fx_tremolo_stereo = {
    CP100FX_FX_TYPE_TREMOLO, CP100FX_DSP_STEREO, sizeof(cp100fx_tremolo_instance_t),
    stereo_init, stereo_reset, stereo_needs_process, stereo_process, stereo_parameter, 0
};

static int mono_init(void *storage)
{
    cp100fx_tremolo_mono_instance_t *ctx = (cp100fx_tremolo_mono_instance_t *)storage;
    cp100fx_tremolo_controls_t initial;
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
    cp100fx_tremolo_mono_instance_t *ctx = (cp100fx_tremolo_mono_instance_t *)storage;
    if (!ctx->initialized) return 0;
    mono_state_reset(ctx);
    ctx->fault = 0u;
    return 1;
}

static int mono_needs_process(const void *storage)
{
    const cp100fx_tremolo_mono_instance_t *ctx = (const cp100fx_tremolo_mono_instance_t *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->sw.mix > 0.f);
}

static int mono_parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_tremolo_mono_instance_t *ctx = (cp100fx_tremolo_mono_instance_t *)storage;
    unsigned int local, next;
    cp100fx_tremolo_controls_t prepared;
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
    cp100fx_tremolo_mono_instance_t *ctx = (cp100fx_tremolo_mono_instance_t *)storage;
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
        cp100fx_tremolo_controls_t controls = ctx->snapshots[current & 1u];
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
const cp100fx_dsp_ops_t cp100fx_tremolo_mono = {
    CP100FX_FX_TYPE_TREMOLO, CP100FX_DSP_MONO, sizeof(cp100fx_tremolo_mono_instance_t),
    mono_init, mono_reset, mono_needs_process, mono_process, mono_parameter, 0
};


#if CP100FX_TREMOLO_SINE_PROBE
static int stereo_sine_probe_init(void *storage)
{
    int ok=stereo_init(storage);
    if(ok)((cp100fx_tremolo_instance_t *)storage)->fast_sine=1u;
    return ok;
}
static int mono_sine_probe_init(void *storage)
{
    int ok=mono_init(storage);
    if(ok)((cp100fx_tremolo_mono_instance_t *)storage)->fast_sine=1u;
    return ok;
}
const cp100fx_dsp_ops_t cp100fx_tremolo_sine_probe_stereo={
    CP100FX_FX_TYPE_TREMOLO,CP100FX_DSP_STEREO,sizeof(cp100fx_tremolo_instance_t),
    stereo_sine_probe_init,stereo_reset,stereo_needs_process,stereo_process,stereo_parameter,0
};
const cp100fx_dsp_ops_t cp100fx_tremolo_sine_probe_mono={
    CP100FX_FX_TYPE_TREMOLO,CP100FX_DSP_MONO,sizeof(cp100fx_tremolo_mono_instance_t),
    mono_sine_probe_init,mono_reset,mono_needs_process,mono_process,mono_parameter,0
};
#endif

#if CP100FX_TREMOLO_CONTROL_PROBE
static int stereo_control_init(void *storage)
{
    int ok=stereo_init(storage);
    if(ok)((cp100fx_tremolo_instance_t *)storage)->fast_sine=2u;
    return ok;
}
static int mono_control_init(void *storage)
{
    int ok=mono_init(storage);
    if(ok)((cp100fx_tremolo_mono_instance_t *)storage)->fast_sine=2u;
    return ok;
}
const cp100fx_dsp_ops_t cp100fx_tremolo_control_stereo={
    CP100FX_FX_TYPE_TREMOLO,CP100FX_DSP_STEREO,sizeof(cp100fx_tremolo_instance_t),
    stereo_control_init,stereo_reset,stereo_needs_process,stereo_process,stereo_parameter,0
};
const cp100fx_dsp_ops_t cp100fx_tremolo_control_mono={
    CP100FX_FX_TYPE_TREMOLO,CP100FX_DSP_MONO,sizeof(cp100fx_tremolo_mono_instance_t),
    mono_control_init,mono_reset,mono_needs_process,mono_process,mono_parameter,0
};
#endif
