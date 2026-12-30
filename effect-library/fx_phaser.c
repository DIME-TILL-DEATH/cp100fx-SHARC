#include "fx_phaser.h"
#include <string.h>

static void defaults(fx_phaser_controls *c)
{
    const fx_u8 defaults[7]={32,48,48,64,32,2,0};
    *c = (fx_phaser_controls){0};
    for (unsigned i=0;i<7;i++) (void)legacy_phaser_controls_set(c,i,defaults[i]);
    c->enabled = 1;
}

void fx_phaser_reset(fx_phaser *s)
{
    s->sw.mix=0.f;
    for(unsigned c=0;c<2;c++){memset(&s->channel[c].dsp,0,sizeof s->channel[c].dsp);s->channel[c].dsp.ramp=1.f;}
}
void fx_phaser_init(fx_phaser *s)
{
    memset(s,0,sizeof *s);
    fx_phaser_controls c;
    defaults(&c);
    fx_phaser_apply(s,&c);
    fx_phaser_reset(s);
}
void fx_phaser_get_controls(const fx_phaser *s, fx_phaser_controls *c)
{
    *c = s->channel[0].c;
}

int fx_phaser_prepare(fx_phaser_controls *c, unsigned p, unsigned v)
{
    return p <= 6u && v <= 127u && legacy_phaser_controls_set(c,p,(fx_u8)v);
}

void fx_phaser_apply(fx_phaser *s, const fx_phaser_controls *c)
{
    s->channel[0].c = s->channel[1].c = *c;
}

int fx_phaser_set(fx_phaser *s,unsigned p,unsigned v)
{
    fx_phaser_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_phaser_get_controls(s,&c);
    if (!fx_phaser_prepare(&c,p,v)) return 0;
    fx_phaser_apply(s,&c);
    return 1;
}

int fx_phaser_process(fx_phaser *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_phaser_port_tick(&s->channel[0],l);
        z=legacy_phaser_port_tick(&s->channel[1],r);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}

void fx_phaser_mono_reset(fx_phaser_mono *s)
{
    s->sw.mix = 0.f;
    memset(&s->channel.dsp,0,sizeof s->channel.dsp);
    s->channel.dsp.ramp = 1.f;
}

void fx_phaser_mono_init(fx_phaser_mono *s)
{
    memset(s,0,sizeof *s);
    defaults(&s->channel.c);
    fx_phaser_mono_reset(s);
}

void fx_phaser_mono_get_controls(const fx_phaser_mono *s, fx_phaser_controls *c)
{
    *c = s->channel.c;
}

void fx_phaser_mono_apply(fx_phaser_mono *s, const fx_phaser_controls *c)
{
    s->channel.c = *c;
}

int fx_phaser_mono_set(fx_phaser_mono *s, unsigned p, unsigned v)
{
    fx_phaser_controls c;
    if (p == FX_ENABLE) return fx_switch_set(&s->sw,v);
    fx_phaser_mono_get_controls(s,&c);
    if (!fx_phaser_prepare(&c,p,v)) return 0;
    fx_phaser_mono_apply(s,&c);
    return 1;
}

int fx_phaser_mono_process(fx_phaser_mono *s, float *left, unsigned frames)
{
    if (!left || !frames) return -1;
    if (!fx_switch_active(&s->sw)) return 0;
    for (unsigned i=0u;i<frames;++i) {
        float l=left[i], wet, g;
        if (!fx_switch_active(&s->sw)) break;
        wet = legacy_phaser_port_tick(&s->channel,l);
        g = fx_switch_tick(&s->sw);
        left[i] = fx_mix(l,wet,g);
    }
    return 1;
}
