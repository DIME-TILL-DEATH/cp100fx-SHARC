#include "fx_master_eq.h"
#include <string.h>

void fx_master_eq_reset(fx_master_eq *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);
}
void fx_master_eq_init(fx_master_eq *s)
{
    memset(s,0,sizeof *s);
    (void)legacy_master_init(&s->c,1000.f);s->c.enabled=1;
    fx_master_eq_reset(s);
}
void fx_master_eq_get_controls(const fx_master_eq *s, fx_master_eq_controls *c)
{
    *c = s->c;
}

int fx_master_eq_prepare(fx_master_eq_controls *c, unsigned p, unsigned v)
{
    if (p == FX_FREQUENCY_HZ) {
        if (!v || v >= 24000u) return 0;
        c->mid_hz = (float)v;
        legacy_master_recalc(c,1);
        return 1;
    }
    return p < 3u && v <= 127u && legacy_master_set(c,p==2u?11u:p+8u,(fx_u8)v);
}

void fx_master_eq_apply(fx_master_eq *s, const fx_master_eq_controls *c)
{
    s->c = *c;
}

int fx_master_eq_set(fx_master_eq *s,unsigned p,unsigned v)
{
    fx_master_eq_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_master_eq_get_controls(s,&c);
    if (!fx_master_eq_prepare(&c,p,v)) return 0;
    fx_master_eq_apply(s,&c);
    return 1;
}

int fx_master_eq_process(fx_master_eq *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_master_process(&s->state[0],&s->c,l);z=legacy_master_process(&s->state[1],&s->c,r);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

void fx_master_eq_mono_reset(fx_master_eq_mono *s)
{
    s->sw.mix = 0.f;
    memset(&s->state,0,sizeof s->state);
}

void fx_master_eq_mono_init(fx_master_eq_mono *s)
{
    memset(s,0,sizeof *s);
    (void)legacy_master_init(&s->c,1000.f);
    s->c.enabled = 1;
    fx_master_eq_mono_reset(s);
}

void fx_master_eq_mono_get_controls(const fx_master_eq_mono *s, fx_master_eq_controls *c)
{
    *c = s->c;
}

void fx_master_eq_mono_apply(fx_master_eq_mono *s, const fx_master_eq_controls *c)
{
    s->c = *c;
}

int fx_master_eq_mono_set(fx_master_eq_mono *s, unsigned p, unsigned v)
{
    fx_master_eq_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_master_eq_mono_get_controls(s,&c);
    if (!fx_master_eq_prepare(&c,p,v)) return 0;
    fx_master_eq_mono_apply(s,&c);
    return 1;
}

int fx_master_eq_mono_process(fx_master_eq_mono *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = legacy_master_process(&s->state,&s->c,l);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}
