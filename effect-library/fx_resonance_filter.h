#ifndef FX_LIBRARY_RESONANCE_FILTER_H
#define FX_LIBRARY_RESONANCE_FILTER_H
#include "fx.h"
#include "kernels/legacy_resonance_filter.h"
typedef struct {fx_switch sw;legacy_rf_state state[2];legacy_rf_controls c;unsigned rate;} fx_resonance_filter;
typedef struct {legacy_rf_controls c; unsigned rate;} fx_resonance_filter_controls;

/* Prepare a control-only copy outside audio; apply never resets history. */
void fx_resonance_filter_get_controls(const fx_resonance_filter *s, fx_resonance_filter_controls *c);
int fx_resonance_filter_prepare(fx_resonance_filter_controls *c, unsigned parameter, unsigned value);
void fx_resonance_filter_apply(fx_resonance_filter *s, const fx_resonance_filter_controls *c);

void fx_resonance_filter_init(fx_resonance_filter *s);
void fx_resonance_filter_reset(fx_resonance_filter *s);
int fx_resonance_filter_set(fx_resonance_filter *s,unsigned parameter,unsigned value);
int fx_resonance_filter_process(fx_resonance_filter *s,fx_block b);

/* True mono L implementation, no second plane or channel history.
 * Uses the same local parameter encoding and control preparation. */
typedef struct {fx_switch sw; legacy_rf_state state; legacy_rf_controls c; unsigned rate; } fx_resonance_filter_mono;
void fx_resonance_filter_mono_init(fx_resonance_filter_mono *s);
void fx_resonance_filter_mono_reset(fx_resonance_filter_mono *s);
void fx_resonance_filter_mono_get_controls(const fx_resonance_filter_mono *s, fx_resonance_filter_controls *c);
void fx_resonance_filter_mono_apply(fx_resonance_filter_mono *s, const fx_resonance_filter_controls *c);
int fx_resonance_filter_mono_set(fx_resonance_filter_mono *s, unsigned parameter, unsigned value);
int fx_resonance_filter_mono_process(fx_resonance_filter_mono *s, float *left, unsigned frames);

#endif
