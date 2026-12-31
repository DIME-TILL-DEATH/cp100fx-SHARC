#ifndef CP100FX_TREMOLO_CONTROL_H
#define CP100FX_TREMOLO_CONTROL_H
#include "../../config.h"
#if CP100FX_TREMOLO_CONTROL_PROBE
#include "legacy_tremolo.h"
#include "tremolo_sine.h"
#include "tremolo_saw.h"
/* Eight-sample segments at normal rates, exact evaluation at sharp
 * shaped-sine zero crossings, saw corners, wrap, and fast tap tempos.
 * The phase accumulator and per-sample gain smoothing are unchanged.
 * No table, persistent state, look-ahead audio or added audio latency. */
static inline float cp100fx_tremolo_phase_next(float p,float step)
{p+=step;return p>1.f?0.f:p;}
static inline float cp100fx_tremolo_phase_b(float p)
{p+=.5f;return p>1.f?p-1.f:p;}
static inline int cp100fx_tremolo_segment_safe(unsigned type,float p,float end)
{
    if(type==2u)return p>=.025f&&end<=.975f;
    if(type==0u)return (p>=.025f&&end<=.475f)||(p>=.525f&&end<=.975f);
    return 0;
}
static inline float cp100fx_tremolo_control_wave(unsigned type,float p,
    legacy_tremolo_modulation mod,const cp100fx_tremolo_saw_t *saw)
{
    if(type==0u)return cp100fx_tremolo_sine_fast((unsigned)(65535.f*p),mod.shaping);
    if(type==1u)return p>=mod.threshold;
    return cp100fx_tremolo_saw_eval(saw,mod.normalized<.5f?1.f-p:p);
}
static inline unsigned cp100fx_tremolo_segment(unsigned type,float p,float step,
    unsigned remaining,int stereo,legacy_tremolo_modulation mod,
    const cp100fx_tremolo_saw_t *saw,float *a,float *da,float *b,float *db)
{
    float q=cp100fx_tremolo_phase_b(p);
    *a=cp100fx_tremolo_control_wave(type,p,mod,saw);
    *b=stereo?cp100fx_tremolo_control_wave(type,q,mod,saw):*a;
    *da=*db=0.f;
    if(remaining<8u||step>.00031f||type==1u)return 1u;
    float end=p+7.f*step,qe=q+7.f*step;
    if(!cp100fx_tremolo_segment_safe(type,p,end)||
       (stereo&&!cp100fx_tremolo_segment_safe(type,q,qe)))return 1u;
    *da=(cp100fx_tremolo_control_wave(type,end,mod,saw)-*a)*(1.f/7.f);
    *db=stereo?(cp100fx_tremolo_control_wave(type,qe,mod,saw)-*b)*(1.f/7.f):*da;
    return 8u;
}
#endif
#endif
