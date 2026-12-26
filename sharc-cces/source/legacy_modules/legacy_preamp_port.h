#ifndef LEGACY_PREAMP_PORT_H
#define LEGACY_PREAMP_PORT_H
#include "legacy_eq_port.h"

/* MONO ID26. Shared six-section DF-II bank + asymmetric clip. Tone
 * coefficient generation remains algebraic/source-assisted. */
typedef struct {
    legacy_biquad band[6];
    float gain,volume;
    uint8_t low,mid,high;
    int enabled;
} legacy_preamp_controls;
typedef struct {legacy_df2_state band[6];float monitor;} legacy_preamp_state;
static inline void legacy_preamp_recalc(legacy_preamp_controls *c,unsigned pos)
{
    legacy_tone_args a[6];legacy_preamp_tone(c->low,c->mid,c->high,a);
    for(unsigned i=0;i<6;i++){
        if((pos==3&&i!=0)||(pos==4&&i<4)||(pos==5&&(i==0||i>3)))continue;
        c->band[i]=i==3?legacy_shelf(a[i].gain_db,a[i].hz,a[i].q,1):
                         legacy_peaking(a[i].gain_db,a[i].hz,a[i].q);
    }
}
static inline int legacy_preamp_init(legacy_preamp_controls *c,uint8_t gain,uint8_t volume,
    uint8_t low,uint8_t mid,uint8_t high)
{
    if(gain>127||volume>127||low>127||mid>127||high>127)return 0;
    *c=(legacy_preamp_controls){0};c->gain=legacy_preamp_gain(gain);
    c->volume=legacy_ctrl_n(volume);c->low=low;c->mid=mid;c->high=high;
    legacy_preamp_recalc(c,0);return 1;
}
static inline int legacy_preamp_set(legacy_preamp_controls *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    switch(pos){
    case 0:c->gain=legacy_preamp_gain(v);return 1;
    case 1:c->volume=legacy_ctrl_n(v);return 1;
    case 2:return 1; /* reserved, no store */
    case 3:c->low=v;break;
    case 4:c->mid=v;break;
    case 5:c->high=v;break;
    default:return 0;
    }
    legacy_preamp_recalc(c,pos);return 1;
}
static inline float legacy_preamp_clip(float x)
{
    if(x>=0.21696999669075012f){
        float d=x-0.11999999731779099f;
        return 0.5400000214576721f*(d/(fabsf(d)+0.029999999329447746f))-0.19544099271297455f;
    }
    if(x<=-0.7117000222206116f){
        float d=-x-0.5299999713897705f;
        return -(0.800000011920929f*(d/(fabsf(d)+0.10000000149011612f))+0.19569000601768494f);
    }
    return x;
}
static inline float legacy_preamp_process(legacy_preamp_state *s,const legacy_preamp_controls *c,float x)
{
    if(!c->enabled)return x;
    float y=legacy_df2_cascade(s->band,c->band,6,x*c->gain);
    s->monitor=legacy_preamp_clip(y)*c->volume;
    return s->monitor;
}

/* Original ID23 type selection. Caller supplies 22 chronological 1024-word
 * banks from the pinned LDR; coefficient data not republished here.
 * Flat sets flag without rewriting the active bank. Exact FIR latency and
 * the complete Power Amp route remain outside this loader. */
static inline int legacy_amp_select_bank(float active[1024],const float *banks,unsigned type,int *flat)
{
    if(type>22)return 0;
    *flat=type==8;
    if(*flat)return 1;
    if(!banks)return 0;
    const float *src=banks+(type-(type>8))*1024u;
    if(type==2||type==3)for(unsigned i=0;i<1024;i++)active[i]=src[i]*1.5f;
    else for(unsigned i=0;i<1024;i++)active[i]=src[i];
    return 1;
}
#endif
