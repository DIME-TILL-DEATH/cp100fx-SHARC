#include "fx_compressor.h"
#include <string.h>

void fx_compressor_reset(fx_compressor *s)
{
    s->sw.mix=0.f;
    legacy_compressor_reset(&s->state);
}
void fx_compressor_init(fx_compressor *s)
{
    memset(s,0,sizeof *s);
    const uint8_t defaults[5]={32,32,0,10,32};(void)legacy_compressor_init(&s->c,defaults);
    fx_compressor_reset(s);
}
int fx_compressor_set(fx_compressor *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    return v<=127&&legacy_compressor_set(&s->c,p,(uint8_t)v);
}
int fx_compressor_process(fx_compressor *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        float peak=fmaxf(fabsf(l),fabsf(r));
        float y=legacy_compressor_process(&s->state,&s->c,peak,1);
        float gain=peak>1.e-20f?y/peak:0.f;a=l*gain;z=r*gain;
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}
