#include "../dsp_fx.h"
#if CP100FX_FX_SLOTS
/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_resonance_filter.h"
#include <string.h>
#include "legacy_dsp_utils.h"

float legacy_rf_step(uint8_t v) { return 0.000001f+0.0003f*legacy_ctrl_volume(v); }

float legacy_rf_lpf_control(uint8_t v) { return 0.001f+0.02f*legacy_ctrl_n(v); }

float legacy_rf_hpf_control(uint8_t v) { return 0.02f+0.24f*legacy_ctrl_n(v); }

float legacy_rf_resonance_control(uint8_t v) { return 0.1f+0.8f*legacy_ctrl_n(v); }

float legacy_rf_threshold_control(uint8_t v) { return 0.1f+8.0f*legacy_ctrl_n(v); }

float legacy_rf_volume_control(uint8_t v) { return 0.5f+2.0f*legacy_ctrl_n(v); }

float legacy_rf_ext_control(uint8_t v) { return 0.5f*legacy_ctrl_n(v); }

uint64_t legacy_rand_seed(uint32_t seed)
{return (uint64_t)(uint32_t)(seed-1u);}

uint32_t legacy_rand_step(uint64_t *state)
{
    *state=*state*UINT64_C(0x5851f42d4c957f2d)+UINT64_C(0x14057b7ef767814f);
    return (uint32_t)(*state>>32)&UINT32_C(0x7fffffff);
}

uint32_t legacy_rf_original_random(uint32_t seed,void *context)
{
    (void)context;uint64_t state=legacy_rand_seed(seed);return legacy_rand_step(&state);
}

int legacy_rf_set(legacy_rf_controls *c,unsigned pos,uint8_t v)
{
    if(pos<13u&&v>127u)return 0;
    switch(pos){
    case 0:{legacy_crossfade_t m=legacy_mod_mix(v);c->dry=m.dry;c->wet=m.wet;break;}
    case 1:if(v>2)return 0;c->filter=v;break;
    case 2:if(v>2)return 0;c->mode=v;break;
    case 3:c->step=legacy_rf_step(v);break;
    case 4:c->lo=legacy_rf_lpf_control(v);break;
    case 5:c->hi=legacy_rf_hpf_control(v);break;
    case 6:c->resonance=legacy_rf_resonance_control(v);break;
    case 7:c->threshold=legacy_rf_threshold_control(v);break;
    case 8:c->attack=expf(-1.0f/(48000.0f*(.0001f+.05f*legacy_ctrl_n(v))));break;
    case 9:c->release=expf(-1.0f/(48000.0f*(.01f+legacy_ctrl_n(v))));break;
    case 10:c->volume=legacy_rf_volume_control(v);break;
    case 11:c->external=legacy_rf_ext_control(v);break;
    case 12:if(v>6)return 0;c->lfo=v;break;
    case 13:c->time_ms=(uint16_t)((unsigned)v<<8);break;
    case 14:{uint16_t t=(uint16_t)(c->time_ms+v);if(!t)return 0;c->time_ms=t;c->step=(1.0f/48.0f)/t;break;}
    default:return 0;
    }
    return 1;
}

int legacy_rf_modulate(legacy_rf_state *s,const legacy_rf_controls *c,float x,
    legacy_rf_random_fn next,void *context,float *mod)
{
    if(c->mode==1u){
        float a=s->envelope>=x?c->release:c->attack;
        s->envelope=s->envelope*a+x*(1.0f-a);
        float m=s->envelope*c->threshold;
        *mod=m>.5f?.5f:m;
    }else if(c->mode==2u)*mod=c->external;
    else{
        float p=s->phase+c->step;if(p>1)p=0;
        if(c->lfo==0u){s->phase=p;*mod=p>.5f?1-p:p;return 1;}
        static const float periods[7]={0,1,.5f,1.0f/3.0f,.25f,1.0f/6.0f,.125f};
        int trigger=c->lfo==1u?p==0:s->random_phase>periods[c->lfo];
        if(trigger&&!next)return 0;
        s->phase=p;
        if(trigger){
            s->seed=next(s->seed,context);
            s->target=(float)(int32_t)s->seed*0x1p-32f;
            if(c->lfo!=1u)s->random_phase=0;
        }
        if(s->held<s->target)s->held+=.001f;
        else if(s->held>s->target){s->held-=.001f;if(s->held<0)s->held=0;}
        s->random_phase+=c->step;*mod=s->held;
    }
    return 1;
}

float legacy_rf_core(legacy_rf_state *s,const legacy_rf_controls *c,float x,float mod)
{
    float f=(mod*mod)*(4.0f*c->hi)+c->lo,r=1.0f-f,rounded=1.0f-r;
    float q=((5.6f*r)*r+rounded)*(.5f*r);
    float feedback=c->resonance*(1.0f+q);
    float g=(.8f*rounded)*r+f,pole=(g+g)-1.0f;
    float v=x-s->stage[3]*feedback;
    float y1=g*(v+s->previous_input)-s->stage[0]*pole;
    float y2=g*(s->stage[0]+y1)-s->stage[1]*pole;
    float y3=g*(s->stage[1]+y2)-s->stage[2]*pole;
    float y4=g*(s->stage[2]+y3)-s->stage[3]*pole;
    y4-=y4*(y4*y4)*0x1.555582p-3f;
    s->previous_input=v;s->stage[0]=y1;s->stage[1]=y2;s->stage[2]=y3;s->stage[3]=y4;
    float wet=c->filter==0u?y4:c->filter==1u?v-y4:3.0f*(y3-y4);
    return (wet*c->wet-.5f*(x*c->dry))*c->volume;
}

int legacy_rf_process(legacy_rf_state *s,const legacy_rf_controls *c,float x,
    legacy_rf_random_fn next,void *context,float *out)
{
    if(!c->enabled){*out=x;return 1;}
    if(c->mode>2u||c->filter>2u||c->lfo>6u)return 0;
    float mod;
    if(!legacy_rf_modulate(s,c,x,next,context,&mod))return 0;
    *out=legacy_rf_core(s,c,x,mod);return 1;
}

int legacy_rf_process_original(legacy_rf_state *s,const legacy_rf_controls *c,float x,float *out)
{return legacy_rf_process(s,c,x,legacy_rf_original_random,0,out);}

#else
typedef int legacy_resonance_filter_disabled;
#endif
