#ifndef FX_LIBRARY_MASTER_EQ_H
#define FX_LIBRARY_MASTER_EQ_H
#include "fx.h"
#include "kernels/legacy_master_eq.h"
typedef struct {fx_switch sw;legacy_master_state state[2];legacy_master_controls c;} fx_master_eq;
typedef legacy_master_controls fx_master_eq_controls;

/* Prepare a control-only copy outside audio; apply never resets history. */
void fx_master_eq_get_controls(const fx_master_eq *s, fx_master_eq_controls *c);
int fx_master_eq_prepare(fx_master_eq_controls *c, unsigned parameter, unsigned value);
void fx_master_eq_apply(fx_master_eq *s, const fx_master_eq_controls *c);

void fx_master_eq_init(fx_master_eq *s);
void fx_master_eq_reset(fx_master_eq *s);
int fx_master_eq_set(fx_master_eq *s,unsigned parameter,unsigned value);
int fx_master_eq_process(fx_master_eq *s,fx_block b);

/* True mono L implementation, no second plane or channel history.
 * Uses the same local parameter encoding and control preparation. */
typedef struct {fx_switch sw; legacy_master_state state; fx_master_eq_controls c; } fx_master_eq_mono;
void fx_master_eq_mono_init(fx_master_eq_mono *s);
void fx_master_eq_mono_reset(fx_master_eq_mono *s);
void fx_master_eq_mono_get_controls(const fx_master_eq_mono *s, fx_master_eq_controls *c);
void fx_master_eq_mono_apply(fx_master_eq_mono *s, const fx_master_eq_controls *c);
int fx_master_eq_mono_set(fx_master_eq_mono *s, unsigned parameter, unsigned value);
int fx_master_eq_mono_process(fx_master_eq_mono *s, float *left, unsigned frames);

#endif
