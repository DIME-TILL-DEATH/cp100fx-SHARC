#ifndef FX_LIBRARY_EQ_H
#define FX_LIBRARY_EQ_H
#include "fx.h"
#include "kernels/legacy_eq.h"
typedef struct {fx_switch sw;legacy_eq_state state[2];legacy_eq_controls c;} fx_eq;
typedef legacy_eq_controls fx_eq_controls;

/* Prepare a control-only copy outside audio; apply never resets history. */
void fx_eq_get_controls(const fx_eq *s, fx_eq_controls *c);
int fx_eq_prepare(fx_eq_controls *c, unsigned parameter, unsigned value);
void fx_eq_apply(fx_eq *s, const fx_eq_controls *c);

void fx_eq_init(fx_eq *s);
void fx_eq_reset(fx_eq *s);
int fx_eq_set(fx_eq *s,unsigned parameter,unsigned value);
int fx_eq_process(fx_eq *s,fx_block b);

/* True mono L implementation, no second plane or channel history.
 * Uses the same local parameter encoding and control preparation. */
typedef struct {fx_switch sw; legacy_eq_state state; fx_eq_controls c; } fx_eq_mono;
void fx_eq_mono_init(fx_eq_mono *s);
void fx_eq_mono_reset(fx_eq_mono *s);
void fx_eq_mono_get_controls(const fx_eq_mono *s, fx_eq_controls *c);
void fx_eq_mono_apply(fx_eq_mono *s, const fx_eq_controls *c);
int fx_eq_mono_set(fx_eq_mono *s, unsigned parameter, unsigned value);
int fx_eq_mono_process(fx_eq_mono *s, float *left, unsigned frames);

#endif
