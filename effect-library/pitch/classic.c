#include "classic.h"
#include <string.h>

/* Original research kernel: two phase-offset taps on a single circular
 * history. No ADI source copied. No libm in audio loop. */
static float read_tap(const classic_pitch *s, float delay)
{
    unsigned k=(unsigned)delay;
    float f=delay-(float)k;
    unsigned a=(s->write-k)&(CLASSIC_RING-1u);
    unsigned b=(a-1u)&(CLASSIC_RING-1u);
    return fx_mix(s->ring[a],s->ring[b],f);
}
void classic_pitch_reset(classic_pitch *s)
{
    memset(s->ring,0,sizeof s->ring);
    s->write=0u; s->phase=0.f; s->ratio=s->target;
    s->sw.mix=0.f;
}
void classic_pitch_init(classic_pitch *s)
{
    memset(s,0,sizeof *s);
    s->target=1.f; s->wet=1.f;
    classic_pitch_reset(s);
}
int classic_pitch_set(classic_pitch *s,float cents,float wet)
{
    if(!(cents>=-2400.f && cents<=2400.f && wet>=0.f && wet<=1.f)) return 0;
    s->target=powf(2.f,cents/1200.f); s->wet=wet;
    return 1;
}
int classic_pitch_expression(classic_pitch *s,float heel,float toe,float position)
{
    if(!(heel>=-2400.f && heel<=2400.f && toe>=-2400.f && toe<=2400.f
         && position>=0.f && position<=1.f)) return 0;
    return classic_pitch_set(s,fx_mix(heel,toe,position),s->wet);
}
int classic_pitch_enable(classic_pitch *s,unsigned enable)
{
    if(enable>1u) return 0;
    if(enable && !fx_switch_active(&s->sw)) classic_pitch_reset(s);
    return fx_switch_set(&s->sw,enable);
}
int classic_pitch_process(classic_pitch *s,float *left,unsigned frames)
{
    unsigned i;
    if(!left || !frames) return -1;
    if(!fx_switch_active(&s->sw)) return 0;
    for(i=0;i<frames;i++){
        float x=left[i],p=s->phase,q=p+.5f,t,w,a,b,y,offset,g;
        s->ratio+=(s->target-s->ratio)*(1.f/128.f);
        if(q>=1.f) q-=1.f;
        s->ring[s->write]=x;
        a=read_tap(s,2.f+p*CLASSIC_SPAN);
        b=read_tap(s,2.f+q*CLASSIC_SPAN);
        t=p<.5f?2.f*p:2.f*(1.f-p);
        w=t*t*(3.f-2.f*t);
        y=fx_mix(b,a,w);
        offset=s->ratio-1.f;
        g=fabsf(offset)*200.f;
        if(g>1.f) g=1.f;
        left[i]=fx_mix(x,y,g*s->wet*fx_switch_tick(&s->sw));
        p-=offset*(1.f/CLASSIC_SPAN);
        if(p<0.f) p+=1.f;
        else if(p>=1.f) p-=1.f;
        s->phase=p;
        s->write=(s->write+1u)&(CLASSIC_RING-1u);
        if(!fx_switch_active(&s->sw)) break;
    }
    return 1;
}
