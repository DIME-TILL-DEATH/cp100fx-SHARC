#ifndef FX_LIBRARY_TREMOLO_H
#define FX_LIBRARY_TREMOLO_H
#include "fx.h"
#include "kernels/legacy_tremolo.h"
typedef struct {fx_switch sw;legacy_tremolo_state state;unsigned rate;} fx_tremolo;
void fx_tremolo_init(fx_tremolo *s);
void fx_tremolo_reset(fx_tremolo *s);
int fx_tremolo_set(fx_tremolo *s,unsigned parameter,unsigned value);
int fx_tremolo_process(fx_tremolo *s,fx_block b);

#endif
