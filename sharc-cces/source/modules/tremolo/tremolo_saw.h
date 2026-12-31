#ifndef CP100FX_TREMOLO_SAW_H
#define CP100FX_TREMOLO_SAW_H
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

/* Bounded-error experimental power for the Tremolo saw. For binary32
 * x in [2^-24,1], normalize x = m*2^-k, 1<=m<2. Approximate m^e
 * by degree-9 Taylor about 1.5 (|m-1.5|<=0.5). All coefficient/power
 * preparation is foreground. Exponent e is the unchanged shaping law.
 * Normal phase steps are >=0.02083333/65535; 1-p >=2^-24 for stored
 * binary32 p<1. Exceptional inputs use the exact libm fallback.
 * No global mutable table or per-sample allocation. */
enum {CP100FX_SAW_DEGREE=9,CP100FX_SAW_SCALE_MAX=24};
typedef struct {
    float c[CP100FX_SAW_DEGREE+1],scale[CP100FX_SAW_SCALE_MAX+1],exponent;
} cp100fx_tremolo_saw_t;
typedef char cp100fx_saw_binary32[
    (sizeof(float)==sizeof(uint32_t)&&FLT_RADIX==2&&FLT_MANT_DIG==24&&FLT_MAX_EXP==128)?1:-1];

static inline void cp100fx_tremolo_saw_prepare(cp100fx_tremolo_saw_t *s,float exponent)
{
    s->exponent=exponent;
    s->c[0]=powf(1.5f,exponent);
    for(unsigned n=1u;n<=CP100FX_SAW_DEGREE;++n)
        s->c[n]=s->c[n-1u]*(exponent-(float)(n-1u))*(1.f/(1.5f*(float)n));
    const float step=powf(2.f,-exponent);
    s->scale[0]=1.f;
    for(unsigned k=1u;k<=CP100FX_SAW_SCALE_MAX;++k)s->scale[k]=s->scale[k-1u]*step;
}

static inline float cp100fx_tremolo_saw_eval(const cp100fx_tremolo_saw_t *s,float x)
{
    uint32_t bits;
    if(x==0.f||x==1.f)return x;
    if(!(x>=0x1p-24f&&x<1.f))return powf(x,s->exponent);
    memcpy(&bits,&x,sizeof bits);
    unsigned k=127u-((bits>>23)&255u);
    bits=(bits&0x7fffffu)|0x3f800000u;
    float m;
    memcpy(&m,&bits,sizeof m);
    const float z=m-1.5f;
    float y=s->c[CP100FX_SAW_DEGREE];
    for(unsigned n=CP100FX_SAW_DEGREE;n>0u;--n)y=y*z+s->c[n-1u];
    y*=s->scale[k];
    /* Avoid a rounding overshoot of the normalized waveform at unity. */
    return y>1.f?1.f:y<0.f?0.f:y;
}
#endif
