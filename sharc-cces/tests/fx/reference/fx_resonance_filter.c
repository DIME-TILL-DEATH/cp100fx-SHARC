#include "fx_resonance_filter.h"
#include <string.h>

static void defaults(fx_resonance_filter_controls *c)
{
    *c = (fx_resonance_filter_controls){0};
    const fx_u8 defaults[13]={63,0,0,48,32,64,32,32,16,32,32,64,0};
    for(unsigned i=0;i<13;i++)(void)fx_resonance_filter_prepare(c,i,defaults[i]);
    c->c.enabled=1;
}

void fx_resonance_filter_reset(fx_resonance_filter *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);s->state[0].seed=s->state[1].seed=1;
}
void fx_resonance_filter_init(fx_resonance_filter *s)
{
    memset(s,0,sizeof *s);
    fx_resonance_filter_controls c;
    defaults(&c);
    fx_resonance_filter_apply(s,&c);
    fx_resonance_filter_reset(s);
}
void fx_resonance_filter_get_controls(const fx_resonance_filter *s, fx_resonance_filter_controls *c)
{
    c->c = s->c;
    c->rate = s->rate;
}

int fx_resonance_filter_prepare(fx_resonance_filter_controls *c, unsigned p, unsigned v)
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

void fx_resonance_filter_apply(fx_resonance_filter *s, const fx_resonance_filter_controls *c)
{
    s->c = c->c;
    s->rate = c->rate;
}

int fx_resonance_filter_set(fx_resonance_filter *s,unsigned p,unsigned v)
{
    fx_resonance_filter_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_resonance_filter_get_controls(s,&c);
    if (!fx_resonance_filter_prepare(&c,p,v)) return 0;
    fx_resonance_filter_apply(s,&c);
    return 1;
}

int fx_resonance_filter_process(fx_resonance_filter *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        (void)legacy_rf_process_original(&s->state[0],&s->c,l,&a);
        (void)legacy_rf_process_original(&s->state[1],&s->c,r,&z);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

void fx_resonance_filter_mono_reset(fx_resonance_filter_mono *s)
{
    s->sw.mix = 0.f;
    memset(&s->state,0,sizeof s->state);
    s->state.seed = 1;
}

void fx_resonance_filter_mono_init(fx_resonance_filter_mono *s)
{
    fx_resonance_filter_controls c;
    memset(s,0,sizeof *s);
    defaults(&c);
    fx_resonance_filter_mono_apply(s,&c);
    fx_resonance_filter_mono_reset(s);
}

void fx_resonance_filter_mono_get_controls(const fx_resonance_filter_mono *s, fx_resonance_filter_controls *c)
{
    c->c = s->c;
    c->rate = s->rate;
}

void fx_resonance_filter_mono_apply(fx_resonance_filter_mono *s, const fx_resonance_filter_controls *c)
{
    s->c = c->c;
    s->rate = c->rate;
}

int fx_resonance_filter_mono_set(fx_resonance_filter_mono *s, unsigned p, unsigned v)
{
    fx_resonance_filter_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_resonance_filter_mono_get_controls(s,&c);
    if (!fx_resonance_filter_prepare(&c,p,v)) return 0;
    fx_resonance_filter_mono_apply(s,&c);
    return 1;
}

int fx_resonance_filter_mono_process(fx_resonance_filter_mono *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet=l, g;
        if (!fx_switch_active(&s->sw)) break;
        (void)legacy_rf_process_original(&s->state,&s->c,l,&wet);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}
