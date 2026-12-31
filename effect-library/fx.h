#ifndef CP100FX_EFFECT_LIBRARY_H
#define CP100FX_EFFECT_LIBRARY_H
/* Standalone library contract. No board, ISR, graph, SPI or preset dependency.
 * All buffers and mutable state are caller-owned. Calls on one instance
 * must be serialized by its caller. Different instances are independent.
 * Configure/reset/large copies outside realtime process(). */
#include <stdint.h>
#include <math.h>
#define FX_SAMPLE_RATE 48000u
#define FX_HALF_RATE 24000u
#define FX_FADE_FRAMES 128u
enum {FX_ENABLE=256,FX_TIME_MS,FX_TYPE,FX_FREQUENCY_HZ,FX_TAILS};
typedef struct {float *left,*right;unsigned frames;} fx_block;
typedef struct {unsigned enabled;float mix;} fx_switch;
/* Same binary32 representation test used by the target NAM output check.
 * CCES does not provide isfinite() in the current C compiler mode. */
static inline int fx_float_isfinite(float x)
{
    union {float value;uint32_t bits;} sample;
    sample.value=x;
    return (sample.bits&0x7f800000u)!=0x7f800000u;
}
static inline int fx_valid_block(fx_block b)
{return b.left&&b.right&&b.left!=b.right&&b.frames;}
static inline int fx_switch_set(fx_switch *s,unsigned value)
{if(value>1)return 0;s->enabled=value;return 1;}
static inline int fx_switch_active(const fx_switch *s){return s->enabled||s->mix>0.f;}
static inline float fx_switch_tick(fx_switch *s)
{
    const float d=1.f/FX_FADE_FRAMES;
    /* Saturated ramp has finite input and no libm dependency. */
    if (s->enabled) { if (s->mix < 1.f) s->mix += d; if (s->mix > 1.f) s->mix = 1.f; }
    else { if (s->mix > 0.f) s->mix -= d; if (s->mix < 0.f) s->mix = 0.f; }
    return s->mix;
}
static inline float fx_mix(float dry,float wet,float g){return dry+(wet-dry)*g;}
static inline float fx_approach(float a,float b){return a+(b-a)*(1.f/128.f);}
static inline float fx_fir(float *history,unsigned *cursor,const float *taps,unsigned count,float x)
{
    unsigned w=*cursor,j=w;float y=0.f;history[w]=x;
    for(unsigned i=0;i<count;i++){y+=taps[i]*history[j];j=j?j-1u:count-1u;}
    *cursor=w+1u==count?0u:w+1u;return y;
}
#endif
