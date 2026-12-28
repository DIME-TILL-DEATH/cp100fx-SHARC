#ifndef FX_LIBRARY_FLANGER_H
#define FX_LIBRARY_FLANGER_H
#include "fx.h"
#include "kernels/legacy_flanger.h"
typedef struct {fx_switch sw;legacy_flanger_port channel[2];} fx_flanger;
void fx_flanger_init(fx_flanger *s);
void fx_flanger_reset(fx_flanger *s);
int fx_flanger_set(fx_flanger *s,unsigned parameter,unsigned value);
int fx_flanger_process(fx_flanger *s,fx_block b);

#endif
