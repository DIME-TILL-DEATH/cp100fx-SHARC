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
int fx_master_eq_set(fx_master_eq *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    if(p==FX_FREQUENCY_HZ){if(!v||v>=24000)return 0;s->c.mid_hz=(float)v;legacy_master_recalc(&s->c,1);return 1;}
    return p<3&&v<=127&&legacy_master_set(&s->c,p==2?11:p+8,(uint8_t)v);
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
