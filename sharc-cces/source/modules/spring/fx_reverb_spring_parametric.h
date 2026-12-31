#ifndef FX_REVERB_SPRING_PARAMETRIC_H
#define FX_REVERB_SPRING_PARAMETRIC_H
#include "fx_spring_controls.h"
typedef struct {
    spring_low_state low;
    spring_core_path upper;
    spring_core_sos dec[4],interp[4];
    unsigned raw[FX_SPRING_PARAMS],parity,released;
    float tone_state;
    fx_spring_controls live,target;
    fx_tail tail;
} fx_reverb_spring_parametric;
void fx_reverb_spring_parametric_init(fx_reverb_spring_parametric *s);
void fx_reverb_spring_parametric_reset(fx_reverb_spring_parametric *s);
int fx_reverb_spring_parametric_set(fx_reverb_spring_parametric *s,unsigned parameter,unsigned value);
int fx_reverb_spring_parametric_process(fx_reverb_spring_parametric *s,fx_block b);
int fx_reverb_spring_parametric_process_mono(fx_reverb_spring_parametric *s,float *left,unsigned frames);
int fx_reverb_spring_parametric_active(const fx_reverb_spring_parametric *s);
#endif
