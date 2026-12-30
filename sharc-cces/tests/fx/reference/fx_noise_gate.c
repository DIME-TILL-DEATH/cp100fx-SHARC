#include "fx_noise_gate.h"
#include <string.h>

void fx_noise_gate_reset(fx_noise_gate *s)
{
    s->sw.mix=0.f;
    s->envelope=s->gain=0.f;s->open=0;
}
void fx_noise_gate_init(fx_noise_gate *s)
{
    memset(s,0,sizeof *s);
    (void)fx_noise_gate_set(s,0,64);(void)fx_noise_gate_set(s,1,0);(void)fx_noise_gate_set(s,2,8);
    s->release=expf(-100.f/FX_SAMPLE_RATE);
    fx_noise_gate_reset(s);
}
int fx_noise_gate_set(fx_noise_gate *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE)return fx_switch_set(&s->sw,v);
    if(v>127)return 0;
    switch(p){
    case 0:s->threshold=expf(.1151292546497022f*(float)-(int)(17.f+70.f*(127.f-v)/127.f));break;
    case 1:s->attack=1000.f/(FX_SAMPLE_RATE*(10.f*v+1.f));break;
    case 2:s->decay=1000.f/(FX_SAMPLE_RATE*(10.f*v+10.f));break;
    default:return 0;}return 1;
}
int fx_noise_gate_process(fx_noise_gate *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a=l,z=r,g;
        if(!fx_switch_active(&s->sw))break;
        float peak=fmaxf(fabsf(l),fabsf(r));
        s->envelope=fmaxf(peak,s->envelope*s->release);
        if(s->open){if(s->envelope<.8f*s->threshold)s->open=0;}
        else if(s->envelope>=s->threshold)s->open=1;
        s->gain=s->open?fminf(1.f,s->gain+s->attack):fmaxf(0.f,s->gain-s->decay);
        a=l*s->gain;z=r*s->gain;
        g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a,g);b.right[i]=fx_mix(r,z,g);
    }
    return 1;
}
