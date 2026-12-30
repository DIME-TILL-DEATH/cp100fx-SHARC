#include "fx_preamp.h"
#include <string.h>

void fx_preamp_reset(fx_preamp *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);
}
void fx_preamp_init(fx_preamp *s)
{
    memset(s,0,sizeof *s);
    (void)legacy_preamp_init(&s->c,0,127,63,63,63);s->c.enabled=1;
    fx_preamp_reset(s);
}
int fx_preamp_set(fx_preamp *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    return p!=2&&v<=127&&legacy_preamp_set(&s->c,p,(uint8_t)v);
}
int fx_preamp_process(fx_preamp *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_preamp_process(&s->state[0],&s->c,l);z=legacy_preamp_process(&s->state[1],&s->c,r);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}
