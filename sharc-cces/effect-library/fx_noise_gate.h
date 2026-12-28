#ifndef FX_LIBRARY_NOISE_GATE_H
#define FX_LIBRARY_NOISE_GATE_H
#include "fx.h"

typedef struct {fx_switch sw;float threshold,attack,decay,release,envelope,gain;unsigned open;} fx_noise_gate;
void fx_noise_gate_init(fx_noise_gate *s);
void fx_noise_gate_reset(fx_noise_gate *s);
int fx_noise_gate_set(fx_noise_gate *s,unsigned parameter,unsigned value);
int fx_noise_gate_process(fx_noise_gate *s,fx_block b);

#endif
