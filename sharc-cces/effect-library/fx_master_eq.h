#ifndef FX_LIBRARY_MASTER_EQ_H
#define FX_LIBRARY_MASTER_EQ_H
#include "fx.h"
#include "kernels/legacy_master_eq.h"
typedef struct {fx_switch sw;legacy_master_state state[2];legacy_master_controls c;} fx_master_eq;
void fx_master_eq_init(fx_master_eq *s);
void fx_master_eq_reset(fx_master_eq *s);
int fx_master_eq_set(fx_master_eq *s,unsigned parameter,unsigned value);
int fx_master_eq_process(fx_master_eq *s,fx_block b);

#endif
