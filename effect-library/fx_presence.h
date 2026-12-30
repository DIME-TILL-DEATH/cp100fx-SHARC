#ifndef FX_LIBRARY_PRESENCE_H
#define FX_LIBRARY_PRESENCE_H
#include "fx.h"
#include "kernels/legacy_presence.h"
typedef struct {fx_switch sw;legacy_presence_state state[2];legacy_presence_controls c;} fx_presence;
void fx_presence_init(fx_presence *s);
void fx_presence_reset(fx_presence *s);
int fx_presence_set(fx_presence *s,unsigned parameter,unsigned value);
int fx_presence_process(fx_presence *s,fx_block b);

#endif
