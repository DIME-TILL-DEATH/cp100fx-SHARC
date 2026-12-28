#ifndef FX_LIBRARY_CHORUS_H
#define FX_LIBRARY_CHORUS_H
#include "fx.h"
#include "kernels/legacy_chorus.h"
typedef struct {fx_switch sw;legacy_chorus_state state;legacy_chorus_controls c;} fx_chorus;
void fx_chorus_init(fx_chorus *s);
void fx_chorus_reset(fx_chorus *s);
int fx_chorus_set(fx_chorus *s,unsigned parameter,unsigned value);
int fx_chorus_process(fx_chorus *s,fx_block b);

#endif
