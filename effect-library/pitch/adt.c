#include "adt.h"
#include <string.h>
static float base(const pitch_adt *s){return 1248.f-768.f*s->tightness;}
static float noise(pitch_adt *s)
{
    uint32_t x=s->rng;
    x^=x<<13; x^=x>>17; x^=x<<5; s->rng=x;
    return (float)(x>>16)*(2.f/65535.f)-1.f;
}
void pitch_adt_reset(pitch_adt *s)
{
    memset(s->ring,0,sizeof s->ring);
    s->write=0u; s->countdown=0u; s->filled=0u; s->wet_current=s->wet; s->rng=s->seed;
    s->delay=s->target=base(s); s->sw.mix=0.f;
}
void pitch_adt_init(pitch_adt *s,uint32_t seed)
{
    memset(s,0,sizeof *s);
    s->seed=seed?seed:1u; s->tightness=.5f; s->wet=1.f;
    pitch_adt_reset(s);
}
int pitch_adt_set(pitch_adt *s,float tightness,float wet)
{
    if(!(tightness>=0.f && tightness<=1.f && wet>=0.f && wet<=1.f)) return 0;
    s->tightness=tightness; s->wet=wet; return 1;
}
int pitch_adt_enable(pitch_adt *s,unsigned enable)
{
    if(enable>1u) return 0;
    if(enable && !fx_switch_active(&s->sw)) pitch_adt_reset(s);
    return fx_switch_set(&s->sw,enable);
}
int pitch_adt_process(pitch_adt *s,float *left,float *right,unsigned frames)
{
    unsigned i;
    int active;
    if(!fx_valid_block((fx_block){left,right,frames})) return -1;
    active=fx_switch_active(&s->sw);
    for(i=0;i<frames;i++){
        float x=left[i],v,f,y;
        unsigned k,a,b;
        if(!fx_switch_active(&s->sw)){right[i]=x;continue;}
        if(!s->countdown){
            s->target=base(s)+noise(s)*(120.f-96.f*s->tightness);
            s->countdown=2048u+(s->rng&2047u);
        }
        --s->countdown;
        v=(s->target-s->delay)*(1.f/4096.f);
        if(v>.008f) v=.008f;
        else if(v<-.008f) v=-.008f;
        s->delay+=v;
        k=(unsigned)s->delay; f=s->delay-(float)k;
        s->ring[s->write]=x;
        a=(s->write-k)&(ADT_RING-1u); b=(a-1u)&(ADT_RING-1u);
        y=fx_mix(s->ring[a],s->ring[b],f);
        if(s->filled<ADT_RING)++s->filled;
        s->wet_current=fx_approach(s->wet_current,s->wet);
        if(!s->sw.enabled || s->filled>1369u)fx_switch_tick(&s->sw);
        s->write=(s->write+1u)&(ADT_RING-1u);
        right[i]=fx_mix(x,y,s->wet_current*s->sw.mix);
    }
    return active;
}
