#ifndef FX_LIBRARY_PREAMP_H
#define FX_LIBRARY_PREAMP_H
#include "fx.h"
#include "kernels/legacy_preamp.h"
typedef struct {fx_switch sw;legacy_preamp_state state[2];legacy_preamp_controls c;} fx_preamp;
void fx_preamp_init(fx_preamp *s);
void fx_preamp_reset(fx_preamp *s);
int fx_preamp_set(fx_preamp *s,unsigned parameter,unsigned value);
int fx_preamp_process(fx_preamp *s,fx_block b);

typedef legacy_preamp_controls fx_preamp_controls;
#endif
