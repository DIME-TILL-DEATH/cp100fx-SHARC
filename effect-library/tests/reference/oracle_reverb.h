#ifndef FX_ORACLE_REVERB_H
#define FX_ORACLE_REVERB_H
#include "fx_tail.h"
#include "oracle_kernel.h"
typedef struct {
    unsigned type,delay;
    float dry,wet,size_gain,step;
    oracle_legacy_rvd_controls dc;
    oracle_legacy_rv_controls cc;
    oracle_legacy_rv_layout layout;
    legacy_first_order_coeff hp,lp;
} oracle_reverb_controls;
typedef struct {
    oracle_legacy_rv_pre_state pre;
    union {oracle_legacy_rvd_state def;oracle_legacy_rv_state common;} core;
    oracle_reverb_controls live,target;
    legacy_time_return ret;
    legacy_rv_pair held;
    fx_tail tail;
    unsigned parity;
} oracle_reverb_voice;
typedef struct {
    oracle_reverb_voice voice[2];
    unsigned raw[10],active,retiring,enabled,tails;
} oracle_reverb;
void oracle_reverb_init(oracle_reverb *s);
void oracle_reverb_reset(oracle_reverb *s);
int oracle_reverb_set(oracle_reverb *s,unsigned parameter,unsigned value);
int oracle_reverb_process(oracle_reverb *s,fx_block b);
int oracle_reverb_active(const oracle_reverb *s);
#endif
