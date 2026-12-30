#ifndef FX_LIBRARY_CHORUS_H
#define FX_LIBRARY_CHORUS_H
#include "fx.h"
#include "kernels/legacy_chorus.h"
typedef struct {fx_switch sw;legacy_chorus_state state;legacy_chorus_controls c;} fx_chorus;
typedef legacy_chorus_controls fx_chorus_controls;

/* Prepare a control-only copy outside audio; apply never resets history. */
void fx_chorus_get_controls(const fx_chorus *s, fx_chorus_controls *c);
int fx_chorus_prepare(fx_chorus_controls *c, unsigned parameter, unsigned value);
void fx_chorus_apply(fx_chorus *s, const fx_chorus_controls *c);

void fx_chorus_init(fx_chorus *s);
void fx_chorus_reset(fx_chorus *s);
int fx_chorus_set(fx_chorus *s,unsigned parameter,unsigned value);
int fx_chorus_process(fx_chorus *s,fx_block b);

/* True mono L implementation, no second plane or channel history.
 * Uses the same local parameter encoding and control preparation. */
typedef fx_chorus fx_chorus_mono; /* one existing shared wet ring */
void fx_chorus_mono_init(fx_chorus_mono *s);
void fx_chorus_mono_reset(fx_chorus_mono *s);
void fx_chorus_mono_get_controls(const fx_chorus_mono *s, fx_chorus_controls *c);
void fx_chorus_mono_apply(fx_chorus_mono *s, const fx_chorus_controls *c);
int fx_chorus_mono_set(fx_chorus_mono *s, unsigned parameter, unsigned value);
int fx_chorus_mono_process(fx_chorus_mono *s, float *left, unsigned frames);

#endif
