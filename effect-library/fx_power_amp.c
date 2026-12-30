#include "fx_power_amp.h"
#include <string.h>

void fx_power_amp_reset(fx_power_amp *s)
{
    s->sw.mix=0.f;
    memset(s->history,0,sizeof s->history);s->cursor[0]=s->cursor[1]=0;
}
void fx_power_amp_init(fx_power_amp *s)
{
    memset(s,0,sizeof *s);
    (void)legacy_amp_set(&s->c,0,32);(void)legacy_amp_set(&s->c,2,80);s->c.flat=1;s->c.enabled=1;
    fx_power_amp_reset(s);
}
int fx_power_amp_set(fx_power_amp *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE){if(v>1)return 0;if(v&&!fx_switch_active(&s->sw))fx_power_amp_reset(s);return fx_switch_set(&s->sw,v);}
    if(p==FX_TYPE){if(fx_switch_active(&s->sw)||v>22)return 0;
        if(!legacy_amp_select_builtin(s->taps,v,&s->c.flat))return 0;
        fx_power_amp_reset(s);return 1;}
    return v<=127&&legacy_amp_set(&s->c,p,(uint8_t)v);
}
int fx_power_amp_process(fx_power_amp *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        a=legacy_amp_clip(l*s->c.master)*s->c.level*s->c.compensation;
        z=legacy_amp_clip(r*s->c.master)*s->c.level*s->c.compensation;
        if(!s->c.flat){a=fx_fir(s->history[0],&s->cursor[0],s->taps,1024,a);z=fx_fir(s->history[1],&s->cursor[1],s->taps,1024,z);}
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}
