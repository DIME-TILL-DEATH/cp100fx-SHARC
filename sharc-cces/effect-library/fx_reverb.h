#ifndef FX_LIBRARY_REVERB_H
#define FX_LIBRARY_REVERB_H
#include "fx_tail.h"
#include "kernels/legacy_reverb.h"
typedef struct {
    unsigned type,delay;
    float dry,wet,size_gain,step;
    legacy_rvd_controls dc;
    legacy_rv_controls cc;
    legacy_rv_layout layout;
    legacy_first_order_coeff hp,lp;
} fx_reverb_controls;
typedef struct {
    legacy_rv_pre_state pre;
    union {legacy_rvd_state def;legacy_rv_state common;} core;
    fx_reverb_controls live,target;
    legacy_time_return ret;
    legacy_rv_pair held;
    fx_tail tail;
    unsigned parity;
} fx_reverb_voice;
typedef struct {
    fx_reverb_voice voice[2];
    unsigned raw[10],active,retiring,enabled,tails;
} fx_reverb;
void fx_reverb_init(fx_reverb *s);
void fx_reverb_reset(fx_reverb *s);
int fx_reverb_set(fx_reverb *s,unsigned parameter,unsigned value);
int fx_reverb_process(fx_reverb *s,fx_block b);
int fx_reverb_active(const fx_reverb *s);
#endif
