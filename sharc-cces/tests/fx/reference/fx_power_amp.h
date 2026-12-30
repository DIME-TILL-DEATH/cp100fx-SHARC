#ifndef FX_LIBRARY_POWER_AMP_H
#define FX_LIBRARY_POWER_AMP_H
#include "fx.h"
#include "kernels/legacy_power_amp.h"
#include "kernels/legacy_amp_banks.h"
typedef struct {fx_switch sw;legacy_amp_controls c;float taps[1024],history[2][1024];unsigned cursor[2];} fx_power_amp;
void fx_power_amp_init(fx_power_amp *s);
void fx_power_amp_reset(fx_power_amp *s);
int fx_power_amp_set(fx_power_amp *s,unsigned parameter,unsigned value);
int fx_power_amp_process(fx_power_amp *s,fx_block b);

typedef legacy_amp_controls fx_power_amp_controls;
#endif
