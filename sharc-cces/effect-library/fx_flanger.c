#include "fx_flanger.h"
#include <string.h>

void fx_flanger_reset(fx_flanger *s)
{
    s->sw.mix=0.f;
    for(unsigned c=0;c<2;c++){memset(&s->channel[c].dsp,0,sizeof s->channel[c].dsp);s->channel[c].dsp.ramp=1.f;}
}
void fx_flanger_init(fx_flanger *s)
{
    memset(s,0,sizeof *s);
    const uint8_t defaults[7]={32,1,48,48,24,32,0};
    for(unsigned c=0;c<2;c++){for(unsigned i=0;i<7;i++)(void)legacy_flanger_port_set(&s->channel[c],i,defaults[i]);s->channel[c].enabled=1;}
    fx_flanger_reset(s);
}
int fx_flanger_set(fx_flanger *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    if(p>6||v>127||!legacy_flanger_port_set(&s->channel[0],p,(uint8_t)v))return 0;
    return legacy_flanger_port_set(&s->channel[1],p,(uint8_t)v);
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
