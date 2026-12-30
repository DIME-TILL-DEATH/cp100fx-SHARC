#include "fx_tremolo.h"
#include <string.h>

static void defaults(fx_tremolo_controls *c)
{
    *c = (fx_tremolo_controls){0};
    c->step = .00001f;
    c->mod.shaping = .01f;
    (void)fx_tremolo_prepare(c,0u,48u);
    (void)fx_tremolo_prepare(c,1u,48u);
    (void)fx_tremolo_prepare(c,2u,48u);
}

void fx_tremolo_reset(fx_tremolo *s)
{
    s->sw.mix=0.f;
    s->state.phase=s->state.phase_b=0;s->state.gain=s->state.target=(legacy_tremolo_pair){1,1};s->state.wave=(legacy_tremolo_pair){0,0};
}
void fx_tremolo_init(fx_tremolo *s)
{
    memset(s,0,sizeof *s);
    fx_tremolo_controls c;
    legacy_tremolo_init(&s->state);
    defaults(&c);
    fx_tremolo_apply(s,&c);
    s->state.enabled=1;
    fx_tremolo_reset(s);
}
void fx_tremolo_get_controls(const fx_tremolo *s, fx_tremolo_controls *c)
{
    c->step = s->state.step;
    c->depth = s->state.depth;
    c->mod = s->state.mod;
    c->time_ms = s->state.time_ms;
    c->type = s->state.type;
    c->stereo = s->state.stereo;
    c->rate = s->rate;
}

int fx_tremolo_prepare(fx_tremolo_controls *c, unsigned p, unsigned v)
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
    return 1;
}

void fx_tremolo_apply(fx_tremolo *s, const fx_tremolo_controls *c)
{
    s->state.step = c->step;
    s->state.depth = c->depth;
    s->state.mod = c->mod;
    s->state.time_ms = c->time_ms;
    s->state.type = c->type;
    s->state.stereo = c->stereo;
    s->rate = c->rate;
}

int fx_tremolo_set(fx_tremolo *s,unsigned p,unsigned v)
{
    fx_tremolo_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_tremolo_get_controls(s,&c);
    if (!fx_tremolo_prepare(&c,p,v)) return 0;
    fx_tremolo_apply(s,&c);
    return 1;
}

int fx_tremolo_process(fx_tremolo *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        legacy_tremolo_pair y=legacy_tremolo_process(&s->state,(legacy_tremolo_pair){l,r},0);a=y.a;z=y.b;
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

void fx_tremolo_mono_reset(fx_tremolo_mono *s)
{
    s->sw.mix = 0.f;
    s->phase = 0.f;
    s->gain = 1.f;
}

void fx_tremolo_mono_init(fx_tremolo_mono *s)
{
    memset(s,0,sizeof *s);
    defaults(&s->c);
    fx_tremolo_mono_reset(s);
}

void fx_tremolo_mono_get_controls(const fx_tremolo_mono *s, fx_tremolo_controls *c)
{
    *c = s->c;
}

void fx_tremolo_mono_apply(fx_tremolo_mono *s, const fx_tremolo_controls *c)
{
    s->c = *c; /* stereo flag is accepted but has no mono effect */
}

int fx_tremolo_mono_set(fx_tremolo_mono *s, unsigned p, unsigned v)
{
    fx_tremolo_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_tremolo_mono_get_controls(s,&c);
    if (!fx_tremolo_prepare(&c,p,v)) return 0;
    fx_tremolo_mono_apply(s,&c);
    return 1;
}

int fx_tremolo_mono_process(fx_tremolo_mono *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = legacy_tremolo_tick_mono(&s->phase,&s->gain,s->c.step,s->c.depth,s->c.mod,s->c.type,l,0);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}
