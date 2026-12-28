#include "fx_output.h"
#include <string.h>

void fx_output_reset(fx_output *s)
{
    s->sw.mix=0.f;
    s->reserved=0;
}
void fx_output_init(fx_output *s)
{
    memset(s,0,sizeof *s);
    s->reserved=0;
    fx_output_reset(s);
}
int fx_output_set(fx_output *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    (void)p;(void)v;return 0;
}
int fx_output_process(fx_output *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_output_clip(l);z=legacy_output_clip(r);
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}
