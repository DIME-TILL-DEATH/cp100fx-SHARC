#ifndef LEGACY_TREMOLO_H
#define LEGACY_TREMOLO_H
#include "legacy_tremolo_control.h"

/* Research reference, MONO SW12D5F7 and ordinary caller12654E/12673B.
 * No LED/PWM, CCES integration or original libm equivalence. */
typedef struct {float a,b;} legacy_tremolo_pair;
typedef struct {
    float phase,phase_b,step,depth;
    legacy_tremolo_modulation mod;
    legacy_tremolo_pair wave,target,gain;
    uint16_t time_ms;
    unsigned type;
    int stereo,enabled;
} legacy_tremolo_state;

static inline void legacy_tremolo_init(legacy_tremolo_state *s)
{
    *s=(legacy_tremolo_state){0};
    s->step=0.00001f;s->mod.shaping=.01f;
    s->target=s->gain=(legacy_tremolo_pair){1,1};
}
/* ID10 positions. Valid wire values, zero TAP rejected by reference policy. */
static inline int legacy_tremolo_set(legacy_tremolo_state *s,unsigned pos,uint8_t v)
{
    switch(pos){
    case 0:if(v>127)return 0;s->depth=legacy_tremolo_intensity(v);break;
    case 1:if(v>127)return 0;s->step=legacy_tremolo_rate_step(v);break;
    case 2:if(v>127)return 0;s->mod=legacy_tremolo_lfo_mod(v);break;
    case 3:if(v>1)return 0;s->stereo=v;break;
    case 4:s->time_ms=(uint16_t)((unsigned)v<<8);break;
    case 5:{uint16_t t=(uint16_t)(s->time_ms+v);if(!t)return 0;s->time_ms=t;s->step=legacy_tremolo_time_step(t);break;}
    case 6:if(v>2)return 0;s->type=v;break;
    default:return 0;
    }
    return 1;
}
static inline float legacy_tremolo_sine(float p,float shape,const float *bipolar)
{
    float v=bipolar[(unsigned)(65535.0f*p)];
    return .5f*(1.0f+(1.0f+shape)*(v/(shape+fabsf(v))));
}
static inline float legacy_tremolo_smooth(float g,float target)
{
    if(g<target)return g+.01f;
    if(g>target){g-=.01f;if(g<0)g=0;}
    return g;
}
/* Called subroutine semantics: advances phase even if disabled. Caller below
 * skips it during ordinary bypass. Table 69002A has 65536 bipolar entries. */
static inline void legacy_tremolo_tick(legacy_tremolo_state *s,const float *bipolar)
{
    s->phase+=s->step;if(s->phase>1)s->phase=0;
    s->phase_b=s->phase+.5f;if(s->phase_b>1)s->phase_b-=1;
    float p=s->phase,q=s->phase_b;
    if(s->type==0){
        s->wave.a=legacy_tremolo_sine(p,s->mod.shaping,bipolar);
        s->wave.b=legacy_tremolo_sine(q,s->mod.shaping,bipolar);
    }else if(s->type==1){
        s->wave.a=p>=s->mod.threshold;s->wave.b=q>=s->mod.threshold;
    }else{
        float m=s->mod.normalized;
        if(m<.5f){s->mod.threshold=1.0f-1.5f*m;p=1-p;q=1-q;}
        else{s->mod.threshold=1.0f-1.5f*(m-.5f);}
        s->wave.a=powf(p,s->mod.threshold);s->wave.b=powf(q,s->mod.threshold);
    }
    s->target.a=1.5f-s->depth*s->wave.a;
    s->target.b=1.5f-s->depth*s->wave.b;
    if(!s->enabled){s->gain=(legacy_tremolo_pair){1,1};return;}
    if(!s->stereo)s->target.b=s->target.a;
    s->gain.a=legacy_tremolo_smooth(s->gain.a,s->target.a);
    s->gain.b=legacy_tremolo_smooth(s->gain.b,s->target.b);
}
/* Ordinary ISR: skip disabled LFO, force gains to one, then multiply late
 * after time returns. Other routing, limiter/monitor and LEDs are external. */
static inline legacy_tremolo_pair legacy_tremolo_process(legacy_tremolo_state *s,legacy_tremolo_pair in,const float *bipolar)
{
    if(s->enabled)legacy_tremolo_tick(s,bipolar);
    else s->gain=(legacy_tremolo_pair){1,1};
    return (legacy_tremolo_pair){in.a*s->gain.a,in.b*s->gain.b};
}
#endif
