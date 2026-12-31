#ifndef FX_LIBRARY_REVERB_LEGACY_SPRING_H
#define FX_LIBRARY_REVERB_LEGACY_SPRING_H
#include "fx_tail.h"
#include "kernels/reverb_legacy_spring.h"
typedef struct {
    unsigned type,delay;
    float dry,wet,size_gain;
    legacy_rv_spring_controls cc;
    legacy_first_order_coeff hp,lp;
} fx_reverb_legacy_spring_controls;
typedef struct {
    legacy_rv_pre_state pre;
    legacy_rv_spring_state core;
    fx_reverb_legacy_spring_controls live,target;
    legacy_time_return ret;
    legacy_rv_pair held;
    fx_tail tail;
    unsigned parity;
} fx_reverb_legacy_spring_voice;
typedef struct {
    fx_reverb_legacy_spring_voice voice[2];
    unsigned raw[10],active,retiring,enabled,tails;
} fx_reverb_legacy_spring;
/* One caller-owned ring extent per voice; spare is optional. No allocations
 * or history clearing from process. Init/reset/set are serialized foreground. */
#define fx_reverb_legacy_spring_voice_words (LEGACY_RV_SPRING_RING+LEGACY_RV_PRE_WORDS)
int fx_reverb_legacy_spring_init(fx_reverb_legacy_spring *s,float *primary,float *spare,unsigned words_per_voice);
void fx_reverb_legacy_spring_reset(fx_reverb_legacy_spring *s);
int fx_reverb_legacy_spring_set(fx_reverb_legacy_spring *s,unsigned parameter,unsigned value);
int fx_reverb_legacy_spring_process(fx_reverb_legacy_spring *s,fx_block b);
int fx_reverb_legacy_spring_active(const fx_reverb_legacy_spring *s);
/* Serialized foreground only: 1 applied, 0 not ready, -1 preparation failed. */
int fx_reverb_legacy_spring_service_size(fx_reverb_legacy_spring *s);
#endif
