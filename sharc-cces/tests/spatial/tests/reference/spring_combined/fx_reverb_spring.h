#ifndef FX_LIBRARY_REVERB_SPRING_H
#define FX_LIBRARY_REVERB_SPRING_H
#include "fx_tail.h"
#include "kernels/spring_core.h"
/* Research audition parameters; not a wire/preset ABI. All controls 0..127
 * except MODE (0 parametric, 1 hybrid); FX_TYPE aliases MODE. */
enum {FX_SPRING_MIX,FX_SPRING_MODE,FX_SPRING_DECAY,FX_SPRING_DWELL,
      FX_SPRING_TONE,FX_SPRING_DRIP,FX_SPRING_TAIL_LEVEL,FX_SPRING_PARAMS};
typedef struct {float mix,dwell,tone,drip,tail;} fx_spring_controls;
typedef struct {
    spring_core core;
    spring_core_sos dec[4],interp[4];
    const float *ir; /* immutable caller-owned mono causal 24k taps */
    unsigned n,raw[FX_SPRING_PARAMS],parity,released;
    float tone_state;
    fx_spring_controls live,target;
    fx_tail tail;
} fx_reverb_spring;
void fx_reverb_spring_init(fx_reverb_spring *s);
/* Serialized foreground only; reset discards history. */
void fx_reverb_spring_reset(fx_reverb_spring *s);
/* Bind while fully idle, retain until unbound/replaced and idle. No copy.
 * NULL,0 unbinds in parametric mode. No fabricated default IR. */
int fx_reverb_spring_set_ir(fx_reverb_spring *s,const float *ir,unsigned n);
int fx_reverb_spring_set(fx_reverb_spring *s,unsigned parameter,unsigned value);
int fx_reverb_spring_process(fx_reverb_spring *s,fx_block b);
int fx_reverb_spring_process_mono(fx_reverb_spring *s,float *left,unsigned frames);
int fx_reverb_spring_active(const fx_reverb_spring *s);
#endif
