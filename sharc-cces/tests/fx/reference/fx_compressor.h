#ifndef FX_LIBRARY_COMPRESSOR_H
#define FX_LIBRARY_COMPRESSOR_H
#include "fx.h"
#include "kernels/legacy_compressor.h"
typedef struct {fx_switch sw;legacy_compressor_state state;legacy_compressor_controls c;} fx_compressor;
void fx_compressor_init(fx_compressor *s);
void fx_compressor_reset(fx_compressor *s);
int fx_compressor_set(fx_compressor *s,unsigned parameter,unsigned value);
int fx_compressor_process(fx_compressor *s,fx_block b);

typedef legacy_compressor_controls fx_compressor_controls;
#endif
