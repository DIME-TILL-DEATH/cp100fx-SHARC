#include "fx_presence.h"
#include <string.h>

void fx_presence_reset(fx_presence *s)
{
    s->sw.mix=0.f;
    memset(s->state,0,sizeof s->state);
}
void fx_presence_init(fx_presence *s)
{
    memset(s,0,sizeof *s);
    (void)legacy_presence_set(&s->c,0);
    fx_presence_reset(s);
}
int fx_presence_set(fx_presence *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    return p==0&&v<=127&&legacy_presence_set(&s->c,(uint8_t)v);
}
int fx_presence_process(fx_presence *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_presence_process(&s->state[0],&s->c,1,l);z=legacy_presence_process(&s->state[1],&s->c,1,r);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}
