#include "fx_resonance_filter.h"
#include <string.h>

void fx_resonance_filter_reset(fx_resonance_filter *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);s->state[0].seed=s->state[1].seed=1;
}
void fx_resonance_filter_init(fx_resonance_filter *s)
{
    memset(s,0,sizeof *s);
    const uint8_t defaults[13]={63,0,0,48,32,64,32,32,16,32,32,64,0};
    for(unsigned i=0;i<13;i++)(void)fx_resonance_filter_set(s,i,defaults[i]);
    s->c.enabled=1;
    fx_resonance_filter_reset(s);
}
int fx_resonance_filter_set(fx_resonance_filter *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    if(p==FX_TIME_MS){if(v>65535)return 0;s->c.time_ms=(uint16_t)v;s->c.step=v?(1.f/48.f)/v:legacy_rf_step((uint8_t)s->rate);return 1;}
    if(p>=13||v>127||!legacy_rf_set(&s->c,p,(uint8_t)v))return 0;
    if(p==3){s->rate=v;if(s->c.time_ms)s->c.step=(1.f/48.f)/s->c.time_ms;}return 1;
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
