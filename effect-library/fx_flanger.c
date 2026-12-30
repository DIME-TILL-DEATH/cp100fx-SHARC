#include "fx_flanger.h"
#include <string.h>

static void defaults(fx_flanger_controls *c)
{
    const fx_u8 defaults[7]={32,1,48,48,24,32,0};
    *c = (fx_flanger_controls){0};
    for (unsigned i=0;i<7;i++) (void)legacy_flanger_controls_set(c,i,defaults[i]);
    c->enabled = 1;
}

void fx_flanger_reset(fx_flanger *s)
{
    s->sw.mix=0.f;
    for(unsigned c=0;c<2;c++){memset(&s->channel[c].dsp,0,sizeof s->channel[c].dsp);s->channel[c].dsp.ramp=1.f;}
}
void fx_flanger_init(fx_flanger *s)
{
    memset(s,0,sizeof *s);
    fx_flanger_controls c;
    defaults(&c);
    fx_flanger_apply(s,&c);
    fx_flanger_reset(s);
}
void fx_flanger_get_controls(const fx_flanger *s, fx_flanger_controls *c)
{
    *c = s->channel[0].c;
}

int fx_flanger_prepare(fx_flanger_controls *c, unsigned p, unsigned v)
{
    return p <= 6u && v <= 127u && legacy_flanger_controls_set(c,p,(fx_u8)v);
}

void fx_flanger_apply(fx_flanger *s, const fx_flanger_controls *c)
{
    s->channel[0].c = s->channel[1].c = *c;
}

int fx_flanger_set(fx_flanger *s,unsigned p,unsigned v)
{
    fx_flanger_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_flanger_get_controls(s,&c);
    if (!fx_flanger_prepare(&c,p,v)) return 0;
    fx_flanger_apply(s,&c);
    return 1;
}

int fx_flanger_process(fx_flanger *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_flanger_port_tick(&s->channel[0],l,0);
        z=legacy_flanger_port_tick(&s->channel[1],r,0);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

void fx_flanger_mono_reset(fx_flanger_mono *s)
{
    s->sw.mix = 0.f;
    memset(&s->channel.dsp,0,sizeof s->channel.dsp);
    s->channel.dsp.ramp = 1.f;
}

void fx_flanger_mono_init(fx_flanger_mono *s)
{
    memset(s,0,sizeof *s);
    defaults(&s->channel.c);
    fx_flanger_mono_reset(s);
}

void fx_flanger_mono_get_controls(const fx_flanger_mono *s, fx_flanger_controls *c)
{
    *c = s->channel.c;
}

void fx_flanger_mono_apply(fx_flanger_mono *s, const fx_flanger_controls *c)
{
    s->channel.c = *c;
}

int fx_flanger_mono_set(fx_flanger_mono *s, unsigned p, unsigned v)
{
    fx_flanger_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_flanger_mono_get_controls(s,&c);
    if (!fx_flanger_prepare(&c,p,v)) return 0;
    fx_flanger_mono_apply(s,&c);
    return 1;
}

int fx_flanger_mono_process(fx_flanger_mono *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = legacy_flanger_port_tick(&s->channel,l,0);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}
