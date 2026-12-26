#include "fx_phaser.h"
#include <string.h>

void fx_phaser_reset(fx_phaser *s)
{
    s->sw.mix=0.f;
    for(unsigned c=0;c<2;c++){memset(&s->channel[c].dsp,0,sizeof s->channel[c].dsp);s->channel[c].dsp.ramp=1.f;}
}
void fx_phaser_init(fx_phaser *s)
{
    memset(s,0,sizeof *s);
    const uint8_t defaults[7]={32,48,48,64,32,2,0};
    for(unsigned c=0;c<2;c++){for(unsigned i=0;i<7;i++)(void)legacy_phaser_port_set(&s->channel[c],i,defaults[i]);s->channel[c].enabled=1;}
    fx_phaser_reset(s);
}
int fx_phaser_set(fx_phaser *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    if(p>6||v>127||!legacy_phaser_port_set(&s->channel[0],p,(uint8_t)v))return 0;
    return legacy_phaser_port_set(&s->channel[1],p,(uint8_t)v);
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
