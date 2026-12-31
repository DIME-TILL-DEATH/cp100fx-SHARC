#ifndef FX_LIBRARY_REVERB_NONLINEAR_H
#define FX_LIBRARY_REVERB_NONLINEAR_H
#include "fx_tail.h"
#include "fx_reverb_resize.h"
#include "kernels/reverb_network.h"
typedef struct {
    unsigned type,delay;
    float dry,wet,size_gain;
    legacy_rv_controls cc;
    legacy_rv_layout layout;
    legacy_first_order_coeff hp,lp;
} fx_reverb_nonlinear_controls;
typedef struct {
    legacy_rv_pre_state pre;
    legacy_rv_state core;
    fx_reverb_nonlinear_controls live,target;
    legacy_time_return ret;
    legacy_rv_pair held;
    fx_tail tail;
    unsigned parity;
} fx_reverb_nonlinear_voice;
typedef struct {
    fx_reverb_nonlinear_voice voice[2];
    unsigned raw[10],active,retiring,enabled,tails;
    fx_reverb_resize resize;
} fx_reverb_nonlinear;
/* One caller-owned ring extent per voice; spare is optional. No allocations
 * or history clearing from process. Init/reset/set are serialized foreground. */
#define fx_reverb_nonlinear_voice_words (LEGACY_RV_RING+LEGACY_RV_PRE_WORDS)
int fx_reverb_nonlinear_init(fx_reverb_nonlinear *s,float *primary,float *spare,unsigned words_per_voice);
void fx_reverb_nonlinear_reset(fx_reverb_nonlinear *s);
int fx_reverb_nonlinear_set(fx_reverb_nonlinear *s,unsigned parameter,unsigned value);
int fx_reverb_nonlinear_process(fx_reverb_nonlinear *s,fx_block b);
int fx_reverb_nonlinear_active(const fx_reverb_nonlinear *s);
/* Serialized foreground only: 1 applied, 0 not ready, -1 preparation failed. */
int fx_reverb_nonlinear_service_size(fx_reverb_nonlinear *s);
#endif
