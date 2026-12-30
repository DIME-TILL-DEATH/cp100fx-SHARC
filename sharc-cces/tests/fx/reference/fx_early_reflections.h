#ifndef FX_LIBRARY_EARLY_REFLECTIONS_H
#define FX_LIBRARY_EARLY_REFLECTIONS_H
#include "fx_tail.h"
#include "kernels/legacy_early_reflections.h"
typedef struct {
    legacy_er_state dsp;
    legacy_time_fir fir[2];
    legacy_er_pair held;
    fx_tail tail;
    float wet,target_wet,target_dry;
    unsigned parity;
} fx_early_reflections_voice;
typedef struct {
    fx_early_reflections_voice voice[2];
    unsigned mix,size,active,retiring,enabled,tails;
} fx_early_reflections;
void fx_early_reflections_init(fx_early_reflections *s);
void fx_early_reflections_reset(fx_early_reflections *s);
int fx_early_reflections_set(fx_early_reflections *s,unsigned parameter,unsigned value);
int fx_early_reflections_process(fx_early_reflections *s,fx_block b);
int fx_early_reflections_active(const fx_early_reflections *s);
#endif
