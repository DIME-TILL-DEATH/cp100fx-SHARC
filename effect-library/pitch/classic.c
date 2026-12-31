#include "classic.h"
#include <string.h>

/* Original two-head architecture following ADI detune principle. */
static float span(unsigned mode)
{
    return mode==PITCH_FAST?192.f:mode==PITCH_MEDIUM?480.f:960.f;
}
static float read_tap(const classic_pitch *s, float delay)
{
    unsigned k=(unsigned)delay;
    float f=delay-(float)k;
    unsigned a=(s->write-k)&(CLASSIC_RING-1u);
    unsigned b=(a-1u)&(CLASSIC_RING-1u);
    return fx_mix(s->ring[a],s->ring[b],f);
}
static float heads(const classic_pitch *s,float *phase,float width)
{
    float p=*phase,q=p+.5f,t,w,a,b;
    if(q>=1.f) q-=1.f;
    a=read_tap(s,2.f+p*width);
    b=read_tap(s,2.f+q*width);
    t=p<.5f?2.f*p:2.f*(1.f-p);
    w=t*t*(3.f-2.f*t);
    p+=(1.f-s->ratio)/width;
    if(p<0.f) p+=1.f; else if(p>=1.f) p-=1.f;
    *phase=p;
    return fx_mix(b,a,w);
}
void classic_pitch_reset(classic_pitch *s)
{
    memset(s->ring,0,sizeof s->ring);
    s->write=s->filled=s->transition=0u;
    s->phase=s->next_phase=0.f; s->ratio=s->target;
    s->mode=s->requested; s->next_mode=s->mode;
    s->lp1=s->lp2=0.f; s->alpha=s->alpha_target;
    s->filter_mix=s->filter_target;s->wet_current=s->wet;
    s->sw.mix=0.f;
}
void classic_pitch_init(classic_pitch *s)
{
    memset(s,0,sizeof *s);
    s->target=1.f; s->wet=1.f; s->alpha_target=1.f;
    classic_pitch_reset(s);
}
int classic_pitch_set(classic_pitch *s,float cents,float wet)
{
    float r;
    if(!(cents>=-2400.f && cents<=2400.f && wet>=0.f && wet<=1.f)) return 0;
    r=powf(2.f,cents/1200.f);
    s->target=r; s->wet=wet;
    /* Cheap two-pole monotonic prefilter for upward shifts. Not a brickwall. */
    s->alpha_target=1.f-expf(-2.827433388f/(r>1.f?r:1.f));
    s->filter_target=r>1.f?(r-1.f)*4.f:0.f;
    if(s->filter_target>1.f)s->filter_target=1.f;
    return 1;
}
int classic_pitch_expression(classic_pitch *s,float heel,float toe,float position)
{
    if(!(heel>=-2400.f && heel<=2400.f && toe>=-2400.f && toe<=2400.f
         && position>=0.f && position<=1.f)) return 0;
    return classic_pitch_set(s,fx_mix(heel,toe,position),s->wet);
}
int classic_pitch_mode(classic_pitch *s,unsigned mode)
{
    if(mode>PITCH_SLOW)return 0;
    s->requested=mode; return 1;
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
        float x=left[i],y,g;
        s->ratio=fx_approach(s->ratio,s->target);
        s->alpha=fx_approach(s->alpha,s->alpha_target);
        s->filter_mix=fx_approach(s->filter_mix,s->filter_target);
        s->wet_current=fx_approach(s->wet_current,s->wet);
        s->lp1+=s->alpha*(x-s->lp1);s->lp2+=s->alpha*(s->lp1-s->lp2);
        s->ring[s->write]=fx_mix(x,s->lp2,s->filter_mix);
        if(s->filled<CLASSIC_RING)++s->filled;
        if(!s->transition && s->mode!=s->requested && s->filled>(unsigned)span(s->requested)+2u){
            s->next_mode=s->requested;s->next_phase=s->phase;s->transition=1u;
        }
        y=heads(s,&s->phase,span(s->mode));
        if(s->transition){
            float next=heads(s,&s->next_phase,span(s->next_mode));
            y=fx_mix(y,next,(float)s->transition/128.f);
            if(++s->transition>128u){
                s->mode=s->next_mode;s->phase=s->next_phase;s->transition=0u;
            }
        }
        g=fabsf(s->ratio-1.f)*200.f;
        if(g>1.f)g=1.f;
        /* Fill history before wet fade; allow disable to finish at all times. */
        if(!s->sw.enabled || s->filled>(unsigned)span(s->mode)+2u)
            fx_switch_tick(&s->sw);
        left[i]=fx_mix(x,y,g*s->wet_current*s->sw.mix);
        s->write=(s->write+1u)&(CLASSIC_RING-1u);
        if(!fx_switch_active(&s->sw))break;
    }
    return 1;
}
