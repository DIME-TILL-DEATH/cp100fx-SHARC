#include "fx_tremolo.h"
#include <string.h>

void fx_tremolo_reset(fx_tremolo *s)
{
    s->sw.mix=0.f;
    s->state.phase=s->state.phase_b=0;s->state.gain=s->state.target=(legacy_tremolo_pair){1,1};s->state.wave=(legacy_tremolo_pair){0,0};
}
void fx_tremolo_init(fx_tremolo *s)
{
    memset(s,0,sizeof *s);
    legacy_tremolo_init(&s->state);(void)fx_tremolo_set(s,0,48);(void)fx_tremolo_set(s,1,48);
    (void)fx_tremolo_set(s,2,48);s->state.enabled=1;
    fx_tremolo_reset(s);
}
int fx_tremolo_set(fx_tremolo *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    if(p==FX_TIME_MS){if(v>65535)return 0;s->state.time_ms=(uint16_t)v;s->state.step=v?legacy_tremolo_time_step((uint16_t)v):legacy_tremolo_rate_step((uint8_t)s->rate);return 1;}
    if(p>6||p==4||p==5||v>127||!legacy_tremolo_set(&s->state,p,(uint8_t)v))return 0;
    if(p==1){s->rate=v;if(s->state.time_ms)s->state.step=legacy_tremolo_time_step(s->state.time_ms);}return 1;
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
