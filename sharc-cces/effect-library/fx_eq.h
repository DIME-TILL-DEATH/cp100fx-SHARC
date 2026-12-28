#ifndef FX_LIBRARY_EQ_H
#define FX_LIBRARY_EQ_H
#include "fx.h"
#include "kernels/legacy_eq.h"
typedef struct {fx_switch sw;legacy_eq_state state[2];legacy_eq_controls c;} fx_eq;
void fx_eq_init(fx_eq *s);
void fx_eq_reset(fx_eq *s);
int fx_eq_set(fx_eq *s,unsigned parameter,unsigned value);
int fx_eq_process(fx_eq *s,fx_block b);

#endif
