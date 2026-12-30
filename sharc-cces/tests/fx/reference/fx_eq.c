#include "fx_eq.h"
#include <string.h>

void fx_eq_reset(fx_eq *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);
}
void fx_eq_init(fx_eq *s)
{
    memset(s,0,sizeof *s);
    legacy_eq_init(&s->c);s->c.enabled=1;
    fx_eq_reset(s);
}
void fx_eq_get_controls(const fx_eq *s, fx_eq_controls *c)
{
    *c = s->c;
}

int fx_eq_prepare(fx_eq_controls *c, unsigned p, unsigned v)
{
    if (p < 7u) return v <= 127u && legacy_eq_set(c,p,(fx_u8)v);
    return p < 17u && v <= 255u && legacy_eq_set_band(c,p-7u,(fx_u8)v);
}

void fx_eq_apply(fx_eq *s, const fx_eq_controls *c)
{
    s->c = *c;
}

int fx_eq_set(fx_eq *s,unsigned p,unsigned v)
{
    fx_eq_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_eq_get_controls(s,&c);
    if (!fx_eq_prepare(&c,p,v)) return 0;
    fx_eq_apply(s,&c);
    return 1;
}

int fx_eq_process(fx_eq *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_eq_post(&s->state[0],&s->c,l);z=legacy_eq_post(&s->state[1],&s->c,r);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

void fx_eq_mono_reset(fx_eq_mono *s)
{
    s->sw.mix = 0.f;
    memset(&s->state,0,sizeof s->state);
}

void fx_eq_mono_init(fx_eq_mono *s)
{
    memset(s,0,sizeof *s);
    legacy_eq_init(&s->c);
    s->c.enabled = 1;
    fx_eq_mono_reset(s);
}

void fx_eq_mono_get_controls(const fx_eq_mono *s, fx_eq_controls *c)
{
    *c = s->c;
}

void fx_eq_mono_apply(fx_eq_mono *s, const fx_eq_controls *c)
{
    s->c = *c;
}

int fx_eq_mono_set(fx_eq_mono *s, unsigned p, unsigned v)
{
    fx_eq_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_eq_mono_get_controls(s,&c);
    if (!fx_eq_prepare(&c,p,v)) return 0;
    fx_eq_mono_apply(s,&c);
    return 1;
}

int fx_eq_mono_process(fx_eq_mono *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = legacy_eq_post(&s->state,&s->c,l);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}
