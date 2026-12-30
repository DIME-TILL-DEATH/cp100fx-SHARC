#ifndef FX_LIBRARY_DELAY_H
#define FX_LIBRARY_DELAY_H
#include "fx_tail.h"
#include "fx_delay_xfade.h"
typedef struct {
    legacy_delay_controls c;
    legacy_first_order_coeff hp,lp;
    float width,step,dry,wet;
} fx_delay_controls;
typedef struct {
    legacy_delay_state dsp;
    legacy_time_return ret;
    fx_delay_heads heads;
    fx_delay_controls live,target;
    fx_tail tail;
    legacy_rv_pair held;
    float phase;
    unsigned parity;
} fx_delay_voice;
/* Two caller-owned voices support reverse-mode geometry transitions.
 * Normal time changes share one fixed ring and crossfade read taps. */
typedef struct {
    fx_delay_voice voice[2];
    unsigned raw[11],ms,active,retiring,enabled,tails;
} fx_delay;
void fx_delay_init(fx_delay *s);
void fx_delay_reset(fx_delay *s);
int fx_delay_set(fx_delay *s,unsigned parameter,unsigned value);
int fx_delay_process(fx_delay *s,fx_block b);
int fx_delay_active(const fx_delay *s);
#endif
