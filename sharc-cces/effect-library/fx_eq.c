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
int fx_eq_set(fx_eq *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    if(p<7)return v<=127&&legacy_eq_set(&s->c,p,(uint8_t)v);
    return p<17&&v<=255&&legacy_eq_set_band(&s->c,p-7,(uint8_t)v);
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
