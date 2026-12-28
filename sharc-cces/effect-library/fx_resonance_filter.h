#ifndef FX_LIBRARY_RESONANCE_FILTER_H
#define FX_LIBRARY_RESONANCE_FILTER_H
#include "fx.h"
#include "kernels/legacy_resonance_filter.h"
typedef struct {fx_switch sw;legacy_rf_state state[2];legacy_rf_controls c;unsigned rate;} fx_resonance_filter;
void fx_resonance_filter_init(fx_resonance_filter *s);
void fx_resonance_filter_reset(fx_resonance_filter *s);
int fx_resonance_filter_set(fx_resonance_filter *s,unsigned parameter,unsigned value);
int fx_resonance_filter_process(fx_resonance_filter *s,fx_block b);

#endif
