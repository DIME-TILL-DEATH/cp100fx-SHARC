#ifndef CP100FX_TREMOLO_SINE_H
#define CP100FX_TREMOLO_SINE_H
#include "../../config.h"
#if CP100FX_TREMOLO_SINE_PROBE
#include "../common/legacy_dsp_utils.h"
#include <stdint.h>
#include <string.h>
#if defined(CP100FX_DSP_BENCH_HOST) && CP100FX_DSP_BENCH_HOST
/* A deliberately low-precision binary32 seed, not a simulator of RECIPS. */
static inline float cp100fx_recips(float d)
{
    float r=1.f/d;uint32_t bits;
    memcpy(&bits,&r,sizeof bits);bits&=0xffff0000u;
    memcpy(&r,&bits,sizeof r);return r;
}
#else
#include <builtins.h>
static inline float cp100fx_recips(float d){return frecipsf(d);}
#endif
/* All legal Shape values give positive d >= .0005. Two Newton updates
 * after the reciprocal seed; keep the original waveform law and phase. */
static inline float cp100fx_tremolo_sine_fast(unsigned index,float shape)
{
    float v=cp100fx_lfo_bipolar_hot(index),d=shape+fabsf(v);
    float r=cp100fx_recips(d);
    r=r*(2.f-d*r);
    r=r*(2.f-d*r);
    return .5f*(1.f+(1.f+shape)*(v*r));
}
#endif
#endif
